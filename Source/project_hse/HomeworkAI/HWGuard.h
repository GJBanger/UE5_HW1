#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GameFramework/Character.h"
#include "HWGuard.generated.h"

class UBehaviorTree;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class PROJECT_HSE_API AHWGuardController : public AAIController
{
	GENERATED_BODY()

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
};

UCLASS()
class PROJECT_HSE_API AHWGuard : public ACharacter
{
	GENERATED_BODY()

public:
	AHWGuard();
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Ghost")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Ghost")
	bool IsDissolving() const { return bDissolving; }

	bool IsExposedToTorch() const;

	UFUNCTION(BlueprintPure, Category = "Ghost")
	float GetDissolveAmount() const { return DissolveAmount; }

#if WITH_EDITOR
	bool SetGhostMaterial(UMaterialInterface* Material);
#endif

	UPROPERTY(EditAnywhere, Category = "Guard", meta = (ClampMin = "100"))
	float PatrolRadius = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Guard", meta = (ClampMin = "100"))
	float SightRadius = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Guard", meta = (ClampMin = "100"))
	float SprintHearingRadius = 1100.f;

	UPROPERTY(EditAnywhere, Category = "Guard")
	TObjectPtr<UBehaviorTree> BehaviorTree;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(EditAnywhere, Category = "Ghost", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, Category = "Ghost", meta = (ClampMin = "0"))
	float TorchDamagePerSecond = 25.f;

	UPROPERTY(EditAnywhere, Category = "Ghost", meta = (ClampMin = "0.01", Units = "s"))
	float DissolveDuration = 2.f;

	UPROPERTY(EditAnywhere, Category = "Ghost|Appearance")
	TObjectPtr<UMaterialInterface> GhostMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMID;

	float Health = 0.f;
	float DamageAmount = 0.f;
	float DissolveAmount = 0.f;
	bool bDissolving = false;

	void StartDissolve();
};
