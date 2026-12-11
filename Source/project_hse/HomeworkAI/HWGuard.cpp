#include "HWGuard.h"

#include "HWGuardBehavior.h"
#include "HWCharacter.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName GhostDamageParameter(TEXT("DamageAmount"));
	const FName GhostDissolveParameter(TEXT("DissolveAmount"));
}

AHWGuard::AHWGuard()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AHWGuardController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 480.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 260.f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (MeshAsset.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshAsset.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -88), FRotator(0, -90, 0));
	}
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimClass(
		TEXT("/Game/HW2/ABP_HWGuard"));
	if (AnimClass.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(AnimClass.Class);
	}
}

void AHWGuard::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	if (GhostMaterial)
	{
		GhostMID = UMaterialInstanceDynamic::Create(GhostMaterial, this);
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			GetMesh()->SetMaterial(Slot, GhostMID);
		}
	}
}

bool AHWGuard::IsExposedToTorch() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const AHWCharacter* Player = PlayerController ? Cast<AHWCharacter>(PlayerController->GetPawn()) : nullptr;
	if (!Player || !Player->IsTorchLit())
	{
		return false;
	}

	const FVector Source = Player->GetTorchLightLocation();
	const FVector TargetLocation = GetActorLocation();
	const float Radius = Player->GetTorchLightRadius();
	if (Radius <= 0.f || FVector::DistSquared(Source, TargetLocation) > FMath::Square(Radius))
	{
		return false;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(GhostTorchOcclusion), false, this);
	Query.AddIgnoredActor(Player);
	return !GetWorld()->LineTraceTestByChannel(Source, TargetLocation, ECC_Visibility, Query);
}

void AHWGuard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDissolving)
	{
		DissolveAmount = FMath::Min(1.f, DissolveAmount + DeltaSeconds / FMath::Max(0.01f, DissolveDuration));
		if (GhostMID)
		{
			GhostMID->SetScalarParameterValue(GhostDissolveParameter, DissolveAmount);
		}
		if (DissolveAmount >= 1.f)
		{
			DetachFromControllerPendingDestroy();
			Destroy();
		}
		return;
	}

	if (TorchDamagePerSecond > 0.f && IsExposedToTorch())
	{
		Health = FMath::Max(0.f, Health - TorchDamagePerSecond * DeltaSeconds);
		DamageAmount = 1.f;
		if (Health == 0.f)
		{
			StartDissolve();
		}
	}
	else
	{
		DamageAmount = FMath::Max(0.f, DamageAmount - 3.f * DeltaSeconds);
	}

	if (GhostMID)
	{
		GhostMID->SetScalarParameterValue(GhostDamageParameter, DamageAmount);
	}
}

void AHWGuard::StartDissolve()
{
	bDissolving = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (UBehaviorTreeComponent* Tree = Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()))
		{
			Tree->StopTree(EBTStopMode::Forced);
		}
		AI->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
}

#if WITH_EDITOR
bool AHWGuard::SetGhostMaterial(UMaterialInterface* Material)
{
	bool bChanged = GhostMaterial != Material;
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		bChanged |= GetMesh()->GetMaterial(Slot) != Material;
	}
	if (bChanged)
	{
		Modify();
		GetMesh()->Modify();
		GhostMaterial = Material;
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			GetMesh()->SetMaterial(Slot, Material);
		}
		MarkPackageDirty();
	}
	return bChanged;
}
#endif

void AHWGuardController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	const AHWGuard* Guard = Cast<AHWGuard>(InPawn);
	if (!Guard)
	{
		return;
	}

	UBehaviorTree* Tree = Guard->BehaviorTree;
	if (!Tree)
	{
		Tree = NewObject<UBehaviorTree>(this);
		InitializeHWGuardTree(*Tree, *NewObject<UBlackboardData>(Tree));
	}

	UBlackboardComponent* Memory = nullptr;
	if (UseBlackboard(Tree->BlackboardAsset, Memory))
	{
		Memory->ClearValue(HWGuardKeys::Target);
		Memory->ClearValue(HWGuardKeys::InvestigateGoal);
		Memory->ClearValue(HWGuardKeys::LastSeen);
		Memory->ClearValue(HWGuardKeys::PatrolGoal);
		Memory->SetValueAsVector(HWGuardKeys::Home, InPawn->GetActorLocation());
		Memory->SetValueAsEnum(HWGuardKeys::State, static_cast<uint8>(EHWGuardState::Patrol));
		RunBehaviorTree(Tree);
	}
}

void AHWGuardController::OnUnPossess()
{
	if (UBehaviorTreeComponent* Tree = Cast<UBehaviorTreeComponent>(GetBrainComponent()))
	{
		Tree->StopTree(EBTStopMode::Forced);
	}
	Super::OnUnPossess();
}
