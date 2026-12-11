#include "HWCampfire.h"
#include "HomeworkAI/HWGuardNavigation.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"

AHWCampfire::AHWCampfire()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CampfireRoot"));
	SafeZoneNavigation = CreateDefaultSubobject<UHWCampfireNavModifier>(TEXT("SafeZoneNavigation"));

	Logs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Logs"));
	Logs->SetupAttachment(RootComponent);
	Logs->SetCollisionProfileName(TEXT("NoCollision"));
	Logs->SetCanEverAffectNavigation(false);

	Flames = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Flames"));
	Flames->SetupAttachment(RootComponent);
	Flames->SetCollisionProfileName(TEXT("NoCollision"));
	Flames->SetCanEverAffectNavigation(false);
	Flames->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> LogMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FlameMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Logs->SetStaticMesh(LogMesh.Object);
	Flames->SetStaticMesh(FlameMesh.Object);

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetRelativeLocation(FVector(0, 0, 64));
	FireLight->SetMobility(EComponentMobility::Movable);
	FireLight->SetLightColor(FLinearColor(1.f, 0.39f, 0.13f));
	FireLight->SetIntensity(4600.f);
	FireLight->SetAttenuationRadius(1075.f);
	FireLight->SetSourceRadius(14.f);
}

void AHWCampfire::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Logs->ClearInstances();
	Logs->AddInstance(FTransform(FRotator(90, 15, 0), FVector(0, 0, 9), FVector(0.18, 0.18, 0.9)));
	Logs->AddInstance(FTransform(FRotator(90, 75, 0), FVector(0, 0, 13), FVector(0.16, 0.16, 0.86)));
	Logs->AddInstance(FTransform(FRotator(90, 135, 0), FVector(0, 0, 16), FVector(0.15, 0.15, 0.8)));

	Flames->ClearInstances();
	Flames->AddInstance(FTransform(FRotator(-12, 0, 0), FVector(-11, 0, 33), FVector(0.24, 0.22, 0.45)));
	Flames->AddInstance(FTransform(FRotator(10, 0, -9), FVector(9, -5, 37), FVector(0.24, 0.24, 0.53)));
	Flames->AddInstance(FTransform(FRotator(6, 0, 3), FVector(0, 8, 41), FVector(0.23, 0.22, 0.65)));

	SafeZoneNavigation->UpdateNavigationBounds();
	SafeZoneNavigation->RefreshNavigationModifiers();
}

bool AHWCampfire::IsLocationSafe(FVector Location) const
{
	return FVector::DistSquared(GetActorLocation(), Location) <= FMath::Square(SafeZoneRadius);
}

bool AHWCampfire::IsInInteractionRange(FVector Location) const
{
	return FVector::DistSquared(GetActorLocation(), Location) <= FMath::Square(InteractionRadius);
}

#if WITH_EDITOR
void AHWCampfire::SetEnvironmentMaterials(UMaterialInterface* Wood, UMaterialInterface* Fire)
{
	Logs->Modify();
	Logs->SetMaterial(0, Wood);
	Flames->Modify();
	Flames->SetMaterial(0, Fire);
}
#endif
