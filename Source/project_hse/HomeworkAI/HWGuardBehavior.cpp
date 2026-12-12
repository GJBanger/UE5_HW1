#include "HWGuardBehavior.h"

#include "HWCharacter.h"
#include "HWCampfire.h"
#include "HWGuardNavigation.h"
#include "HWGuard.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Float.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"

namespace
{
	const AHWCampfire* FindSafeZone(const UWorld& World, const FVector& Location, bool bGuardClearance = false)
	{
		for (TActorIterator<AHWCampfire> Campfire(&World); Campfire; ++Campfire)
		{
			if (Campfire->IsLocationSafe(Location))
			{
				return *Campfire;
			}
			const FVector Offset = Location - Campfire->GetActorLocation();
			const float Radius = Campfire->GetSafeZoneRadius();
			if (bGuardClearance && Radius > 0.f && FMath::Abs(Offset.Z) <= Radius &&
				Offset.SizeSquared2D() <= FMath::Square(Radius + UHWCampfireNavModifier::GuardClearance))
			{
				return *Campfire;
			}
		}

		return nullptr;
	}

	bool IsEscapePathSafe(const FNavigationPath& Path, const TArray<const AHWCampfire*>& Campfires)
	{
		const TArray<FNavPathPoint>& Points = Path.GetPathPoints();
		for (const AHWCampfire* Campfire : Campfires)
		{
			const FVector Center = Campfire->GetActorLocation();
			const float Radius = Campfire->GetSafeZoneRadius();
			const double RadiusSquared = FMath::Square(Radius);
			for (int32 Index = 1; Index < Points.Num(); ++Index)
			{
				const FVector Start = Points[Index - 1].Location;
				const FVector End = Points[Index].Location;
				if (FMath::Min(Start.Z, End.Z) > Center.Z + Radius || FMath::Max(Start.Z, End.Z) < Center.Z - Radius ||
					FVector::DistSquared2D(Start, Center) < RadiusSquared)
				{
					continue;
				}

				if (FMath::PointDistToSegmentSquared(FVector(Center.X, Center.Y, 0), FVector(Start.X, Start.Y, 0),
					FVector(End.X, End.Y, 0)) < RadiusSquared)
				{
					return false;
				}
			}
		}
		return true;
	}
}

UHWGuardSenseService::UHWGuardSenseService()
{
	NodeName = TEXT("Observe player, sprint noise and light");
	Interval = 0.15f;
	RandomDeviation = 0.f;
	bCallTickOnSearchStart = true;
}

void UHWGuardSenseService::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	AAIController* Controller = OwnerComp.GetAIOwner();
	UBlackboardComponent* Memory = OwnerComp.GetBlackboardComponent();
	const AHWGuard* Guard = Controller ? Cast<AHWGuard>(Controller->GetPawn()) : nullptr;
	if (!Guard || Guard->IsDissolving() || !Memory)
	{
		return;
	}

	UWorld& World = *Guard->GetWorld();
	const APlayerController* PlayerController = World.GetFirstPlayerController();
	AHWCharacter* Player = PlayerController ? Cast<AHWCharacter>(PlayerController->GetPawn()) : nullptr;
	const FVector GuardLocation = Guard->GetActorLocation();
	const bool bExposed = Guard->IsExposedToTorch();
	const float Now = World.GetTimeSeconds();
	if (bExposed)
	{
		Memory->SetValueAsFloat(HWGuardKeys::FleeUntil, Now + 0.7f);
	}
	const bool bShouldFlee = bExposed || FindSafeZone(World, GuardLocation, true) ||
		Now < Memory->GetValueAsFloat(HWGuardKeys::FleeUntil);
	Memory->SetValueAsBool(HWGuardKeys::TorchExposed, bExposed);

	const FVector PlayerLocation = Player ? Player->GetActorLocation() : FVector::ZeroVector;
	const FVector Offset = PlayerLocation - GuardLocation;
	const bool bWasChasing = Memory->GetValueAsObject(HWGuardKeys::Target) != nullptr;
	const bool bPlayerSafe = Player && FindSafeZone(World, PlayerLocation);
	const bool bInSightCone = Offset.SizeSquared2D() < FMath::Square(200.f) ||
		FVector::DotProduct(Guard->GetActorForwardVector(), Offset.GetSafeNormal2D()) >= 0.5f;
	const bool bVisible = Player && !bPlayerSafe && Offset.SizeSquared() <= FMath::Square(Guard->SightRadius) &&
		(bWasChasing || bInSightCone) && Controller->LineOfSightTo(Player);

	EHWGuardState NormalState = EHWGuardState::Patrol;
	if (bVisible)
	{
		Memory->SetValueAsVector(HWGuardKeys::LastSeen, PlayerLocation);
		Memory->SetValueAsObject(HWGuardKeys::Target, Player);
		Memory->ClearValue(HWGuardKeys::InvestigateGoal);
		NormalState = EHWGuardState::Chase;
	}
	else
	{
		const FVector LastSeen = Memory->GetValueAsVector(HWGuardKeys::LastSeen);
		if (bWasChasing && FAISystem::IsValidLocation(LastSeen) && !FindSafeZone(World, LastSeen))
		{
			Memory->SetValueAsVector(HWGuardKeys::InvestigateGoal, LastSeen);
		}
		else if (Player && !bPlayerSafe && Player->bIsSprinting && Player->GetCharacterMovement()->IsMovingOnGround() &&
			Player->GetVelocity().SizeSquared2D() > FMath::Square(100.f) &&
			Offset.SizeSquared() <= FMath::Square(Guard->SprintHearingRadius) &&
			!FAISystem::IsValidLocation(Memory->GetValueAsVector(HWGuardKeys::InvestigateGoal)))
		{
			Memory->SetValueAsVector(HWGuardKeys::InvestigateGoal, PlayerLocation);
		}

		const FVector Investigate = Memory->GetValueAsVector(HWGuardKeys::InvestigateGoal);
		if (FAISystem::IsValidLocation(Investigate) && !FindSafeZone(World, Investigate))
		{
			NormalState = EHWGuardState::Investigate;
		}
		else
		{
			Memory->ClearValue(HWGuardKeys::InvestigateGoal);
		}
		Memory->ClearValue(HWGuardKeys::Target);
	}

	Memory->SetValueAsEnum(HWGuardKeys::State, static_cast<uint8>(bShouldFlee ? EHWGuardState::Flee : NormalState));
	Memory->SetValueAsBool(HWGuardKeys::ShouldFlee, bShouldFlee);
	if (!bShouldFlee)
	{
		Memory->ClearValue(HWGuardKeys::FleeGoal);
	}
}

UHWGuardFleeGoalTask::UHWGuardFleeGoalTask()
{
	NodeName = TEXT("Find a safe retreat");
}

EBTNodeResult::Type UHWGuardFleeGoalTask::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* Controller = OwnerComp.GetAIOwner();
	UBlackboardComponent* Memory = OwnerComp.GetBlackboardComponent();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	if (!Controller || !Controller->GetPawn() || !Memory || !Navigation)
	{
		return EBTNodeResult::Failed;
	}

	ANavigationData* NavData = Navigation->GetNavDataForProps(Controller->GetNavAgentPropertiesRef());
	if (!NavData)
	{
		return EBTNodeResult::Failed;
	}

	UWorld& World = *OwnerComp.GetWorld();
	const FVector Start = Controller->GetNavAgentLocation();
	const AHWCampfire* StartZone = FindSafeZone(World, Controller->GetPawn()->GetActorLocation(), true);
	const APlayerController* PlayerController = World.GetFirstPlayerController();
	const AHWCharacter* Player = PlayerController ? Cast<AHWCharacter>(PlayerController->GetPawn()) : nullptr;
	const bool bExposed = Player && Memory->GetValueAsBool(HWGuardKeys::TorchExposed);
	if (!StartZone && !bExposed)
	{
		return EBTNodeResult::Failed;
	}

	const FVector Threat = StartZone ? StartZone->GetActorLocation() : Player->GetTorchLightLocation();
	const FVector Away = (Start - Threat).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const auto NormalFilter = UNavigationQueryFilter::GetQueryFilter<UHWGuardNavigationFilter>(*NavData);
	const auto ExitFilter = UNavigationQueryFilter::GetQueryFilter<UHWGuardExitFilter>(*NavData);
	const auto& SearchFilter = StartZone ? ExitFilter : NormalFilter;
	TArray<const AHWCampfire*> Campfires;
	for (TActorIterator<AHWCampfire> Campfire(&World); Campfire; ++Campfire)
	{
		Campfires.Add(*Campfire);
	}

	double BestScore = -TNumericLimits<double>::Max();
	FVector BestGoal = FAISystem::InvalidLocation;
	for (const float Distance : { 300.f, 575.f, 900.f, 1200.f })
	{
		for (int32 Direction = 0; Direction < 12; ++Direction)
		{
			const FVector Candidate = Start + Away.RotateAngleAxis(Direction * 30.f, FVector::UpVector) * Distance;
			FNavLocation Goal;
			if (!Navigation->ProjectPointToNavigation(Candidate, Goal, FVector(140, 140, 250), NavData, NormalFilter) ||
				FindSafeZone(World, Goal.Location, true) ||
				FVector::DistSquared2D(Start, Goal.Location) < FMath::Square(100.f) ||
				(!StartZone && FVector::DistSquared2D(Goal.Location, Threat) <= FVector::DistSquared2D(Start, Threat)))
			{
				continue;
			}

			FPathFindingQuery Query(Controller, *NavData, Start, Goal.Location, SearchFilter);
			Query.SetAllowPartialPaths(false);
			const FPathFindingResult Route = Navigation->FindPathSync(Query);
			if (!Route.IsSuccessful() || !Route.Path.IsValid() || !IsEscapePathSafe(*Route.Path, Campfires))
			{
				continue;
			}

			const double Score = FVector::Dist2D(Goal.Location, Threat) - 0.55 * Route.Path->GetLength();
			if (Score > BestScore)
			{
				BestScore = Score;
				BestGoal = Goal.Location;
			}
		}
	}

	if (!FAISystem::IsValidLocation(BestGoal))
	{
		return EBTNodeResult::Failed;
	}
	Memory->SetValueAsVector(HWGuardKeys::FleeGoal, BestGoal);
	return EBTNodeResult::Succeeded;
}


UHWGuardPatrolGoalTask::UHWGuardPatrolGoalTask()
{
	NodeName = TEXT("Choose reachable point around home");
}

EBTNodeResult::Type UHWGuardPatrolGoalTask::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* Controller = OwnerComp.GetAIOwner();
	const AHWGuard* Guard = Controller ? Cast<AHWGuard>(Controller->GetPawn()) : nullptr;
	UBlackboardComponent* Memory = OwnerComp.GetBlackboardComponent();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	if (!Guard || !Memory || !Navigation)
	{
		return EBTNodeResult::Failed;
	}

	const FVector Origin = Memory->GetValueAsVector(HWGuardKeys::Home);
	FNavLocation NavOrigin;
	FNavLocation Goal;
	ANavigationData* NavData = Navigation->GetNavDataForProps(Controller->GetNavAgentPropertiesRef());
	if (!NavData)
	{
		return EBTNodeResult::Failed;
	}
	const auto Filter = UNavigationQueryFilter::GetQueryFilter<UHWGuardNavigationFilter>(*NavData);
	if (!Navigation->ProjectPointToNavigation(Origin, NavOrigin, FVector(350, 350, 250), NavData, Filter) ||
		!Navigation->GetRandomReachablePointInRadius(NavOrigin.Location, Guard->PatrolRadius, Goal, NavData, Filter) ||
		FVector::DistSquared2D(Origin, Goal.Location) > FMath::Square(Guard->PatrolRadius))
	{
		return EBTNodeResult::Failed;
	}

	Memory->SetValueAsVector(HWGuardKeys::PatrolGoal, Goal.Location);
	return EBTNodeResult::Succeeded;
}

UHWGuardMoveTask::UHWGuardMoveTask()
{
	bNotifyTaskFinished = true;
}

void UHWGuardMoveTask::SetGoal(FName Key)
{
	BlackboardKey.SelectedKeyName = Key;
	NodeName = FString::Printf(TEXT("Move To: %s"), *Key.ToString());
	bObserveBlackboardValue = Key == HWGuardKeys::Target;
	bTrackMovingGoal = Key == HWGuardKeys::Target;
	bAllowPartialPath = false;
	FilterClass = TSubclassOf<UNavigationQueryFilter>(UHWGuardNavigationFilter::StaticClass());
	AcceptableRadius = Key == HWGuardKeys::Target ? 85.f : Key == HWGuardKeys::FleeGoal ? 15.f : 45.f;
	if (Key == HWGuardKeys::FleeGoal)
	{
		bReachTestIncludesAgentRadius = false;
	}
}

UAITask_MoveTo* UHWGuardMoveTask::PrepareMoveTask(UBehaviorTreeComponent& OwnerComp,
	UAITask_MoveTo* ExistingTask, FAIMoveRequest& MoveRequest)
{
	const AAIController* Controller = OwnerComp.GetAIOwner();
	if (GetSelectedBlackboardKey() == HWGuardKeys::FleeGoal && Controller && Controller->GetPawn() &&
		FindSafeZone(*Controller->GetWorld(), Controller->GetPawn()->GetActorLocation(), true))
	{
		MoveRequest.SetNavigationFilter(UHWGuardExitFilter::StaticClass());
	}
	return Super::PrepareMoveTask(OwnerComp, ExistingTask, MoveRequest);
}

void UHWGuardMoveTask::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
	EBTNodeResult::Type TaskResult)
{
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
	if ((TaskResult == EBTNodeResult::Succeeded || TaskResult == EBTNodeResult::Failed) &&
		GetSelectedBlackboardKey() == HWGuardKeys::InvestigateGoal)
	{
		UBlackboardComponent* Memory = OwnerComp.GetBlackboardComponent();
		Memory->ClearValue(HWGuardKeys::InvestigateGoal);
	}
}

UHWGuardHasGoal::UHWGuardHasGoal()
{
	FlowAbortMode = EBTFlowAbortMode::Both;
	NotifyObserver = EBTBlackboardRestart::ResultChange;
	OperationType = EBasicKeyOperation::Set;
#if WITH_EDITORONLY_DATA
	BasicOperation = EBasicKeyOperation::Set;
#endif
}

void UHWGuardHasGoal::SetGoal(FName Key)
{
	BlackboardKey.SelectedKeyName = Key;
	NodeName = FString::Printf(TEXT("%s is set"), *Key.ToString());
#if WITH_EDITOR
	BuildDescription();
#endif
}

void InitializeHWGuardTree(UBehaviorTree& Tree, UBlackboardData& Blackboard)
{
	Tree.BlackboardAsset = &Blackboard;
	Blackboard.UpdatePersistentKey<UBlackboardKeyType_Bool>(HWGuardKeys::TorchExposed);
	Blackboard.UpdatePersistentKey<UBlackboardKeyType_Bool>(HWGuardKeys::ShouldFlee);
	Blackboard.UpdatePersistentKey<UBlackboardKeyType_Float>(HWGuardKeys::FleeUntil);
	for (const FName& Key : { HWGuardKeys::Home, HWGuardKeys::PatrolGoal, HWGuardKeys::InvestigateGoal, HWGuardKeys::LastSeen, HWGuardKeys::FleeGoal })
	{
		Blackboard.UpdatePersistentKey<UBlackboardKeyType_Vector>(Key);
	}
	if (UBlackboardKeyType_Object* Key = Blackboard.UpdatePersistentKey<UBlackboardKeyType_Object>(HWGuardKeys::Target))
	{
		Key->BaseClass = AHWCharacter::StaticClass();
	}
	if (UBlackboardKeyType_Enum* Key = Blackboard.UpdatePersistentKey<UBlackboardKeyType_Enum>(HWGuardKeys::State))
	{
		Key->EnumType = StaticEnum<EHWGuardState>();
	}

	UBTComposite_Selector* Root = NewObject<UBTComposite_Selector>(&Tree);
	Root->NodeName = TEXT("Guard behavior");
	Tree.RootNode = Root;
	Root->Services.Add(NewObject<UHWGuardSenseService>(&Tree));

	UBTComposite_Selector* Flee = NewObject<UBTComposite_Selector>(&Tree);
	Flee->NodeName = TEXT("Flee");
	FBTCompositeChild& FleeChild = Root->Children.AddDefaulted_GetRef();
	FleeChild.ChildComposite = Flee;
	UHWGuardHasGoal* ShouldFlee = NewObject<UHWGuardHasGoal>(&Tree);
	ShouldFlee->SetGoal(HWGuardKeys::ShouldFlee);
	FleeChild.Decorators.Add(ShouldFlee);

	UBTComposite_Sequence* Retreat = NewObject<UBTComposite_Sequence>(&Tree);
	Retreat->NodeName = TEXT("Retreat");
	Flee->Children.AddDefaulted_GetRef().ChildComposite = Retreat;
	Retreat->Children.AddDefaulted_GetRef().ChildTask = NewObject<UHWGuardFleeGoalTask>(&Tree);
	UHWGuardMoveTask* RetreatMove = NewObject<UHWGuardMoveTask>(&Tree);
	RetreatMove->SetGoal(HWGuardKeys::FleeGoal);
	Retreat->Children.AddDefaulted_GetRef().ChildTask = RetreatMove;

	UBTTask_Wait* Retry = NewObject<UBTTask_Wait>(&Tree);
	Retry->WaitTime = 0.3f;
	Retry->RandomDeviation = 0.f;
	Flee->Children.AddDefaulted_GetRef().ChildTask = Retry;

	for (const FName& Key : { HWGuardKeys::Target, HWGuardKeys::InvestigateGoal, HWGuardKeys::PatrolGoal })
	{
		UBTComposite_Sequence* Branch = NewObject<UBTComposite_Sequence>(&Tree);
		Branch->NodeName = Key == HWGuardKeys::Target ? TEXT("Chase") : Key == HWGuardKeys::InvestigateGoal ? TEXT("Investigate") : TEXT("Patrol");
		FBTCompositeChild& RootChild = Root->Children.AddDefaulted_GetRef();
		RootChild.ChildComposite = Branch;
		if (Key != HWGuardKeys::PatrolGoal)
		{
			UHWGuardHasGoal* Condition = NewObject<UHWGuardHasGoal>(&Tree);
			Condition->SetGoal(Key);
			RootChild.Decorators.Add(Condition);
		}
		else
		{
			// Wait before choosing a point so missing or still-building nav data can recover.
			UBTTask_Wait* Wait = NewObject<UBTTask_Wait>(&Tree);
			Wait->WaitTime = 0.6f;
			Branch->Children.AddDefaulted_GetRef().ChildTask = Wait;
			Branch->Children.AddDefaulted_GetRef().ChildTask = NewObject<UHWGuardPatrolGoalTask>(&Tree);
		}
		UHWGuardMoveTask* Move = NewObject<UHWGuardMoveTask>(&Tree);
		Move->SetGoal(Key);
		Branch->Children.AddDefaulted_GetRef().ChildTask = Move;
	}
}
