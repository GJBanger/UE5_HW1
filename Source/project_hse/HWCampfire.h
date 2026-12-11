#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HWCampfire.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UHWCampfireNavModifier;

UCLASS()
class PROJECT_HSE_API AHWCampfire : public AActor
{
	GENERATED_BODY()

public:
	AHWCampfire();
	virtual void OnConstruction(const FTransform& Transform) override;

	UFUNCTION(BlueprintPure, Category = "Campfire")
	bool IsLocationSafe(FVector Location) const;

	UFUNCTION(BlueprintPure, Category = "Campfire")
	float GetSafeZoneRadius() const { return SafeZoneRadius; }

	UFUNCTION(BlueprintPure, Category = "Campfire")
	bool IsInInteractionRange(FVector Location) const;

#if WITH_EDITOR
	void SetEnvironmentMaterials(UMaterialInterface* Wood, UMaterialInterface* Fire);
#endif

private:
	UPROPERTY(VisibleAnywhere, Category = "Campfire")
	TObjectPtr<UInstancedStaticMeshComponent> Logs;

	UPROPERTY(VisibleAnywhere, Category = "Campfire")
	TObjectPtr<UInstancedStaticMeshComponent> Flames;

	UPROPERTY(VisibleAnywhere, Category = "Campfire")
	TObjectPtr<UPointLightComponent> FireLight;

	UPROPERTY(VisibleAnywhere, Category = "Campfire")
	TObjectPtr<UHWCampfireNavModifier> SafeZoneNavigation;

	UPROPERTY(EditAnywhere, Category = "Campfire", meta = (ClampMin = "0", Units = "cm"))
	float SafeZoneRadius = 315.f;

	UPROPERTY(EditAnywhere, Category = "Campfire", meta = (ClampMin = "0", Units = "cm"))
	float InteractionRadius = 210.f;
};
