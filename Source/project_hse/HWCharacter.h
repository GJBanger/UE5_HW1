#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "HWCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UCameraComponent;
class UHWTorchFuelWidget;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInteractSignature);

UCLASS()
class PROJECT_HSE_API AHWCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHWCharacter();
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractSignature OnInteract;
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	bool bIsSprinting = false;
	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	float Stamina = 100.f;
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float MaxStamina = 100.f;
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float StaminaDrainRate = 20.f;
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float StaminaRegenRate = 10.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputMappingContext* DefaultMappingContext;
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* SprintAction;
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* InteractAction;
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* MoveAction;
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* LookAction;
	UPROPERTY(EditAnywhere, Category = "Movement")
	float WalkSpeed = 400.f;
	UPROPERTY(EditAnywhere, Category = "Movement")
	float SprintSpeed = 800.f;

public:
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	UFUNCTION(BlueprintPure, Category = "Torch")
	bool IsTorchLit() const { return bTorchLit; }

	UFUNCTION(BlueprintPure, Category = "Torch")
	float GetTorchFuel() const { return TorchFuel; }

	UFUNCTION(BlueprintPure, Category = "Torch")
	float GetTorchLightRadius() const;

	UFUNCTION(BlueprintPure, Category = "Torch")
	FVector GetTorchLightLocation() const;

	UFUNCTION(BlueprintCallable, Category = "Torch")
	void RefillTorch(float Amount);

private:
	UPROPERTY(VisibleAnywhere, Category = "Torch")
	TObjectPtr<USceneComponent> TorchMount;

	UPROPERTY(VisibleAnywhere, Category = "Torch")
	TObjectPtr<UStaticMeshComponent> TorchHandle;

	UPROPERTY(VisibleAnywhere, Category = "Torch")
	TObjectPtr<UStaticMeshComponent> TorchHead;

	UPROPERTY(VisibleAnywhere, Category = "Torch")
	TObjectPtr<UPointLightComponent> TorchLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TorchHeadMID;

	UPROPERTY(Transient)
	TObjectPtr<UHWTorchFuelWidget> TorchFuelWidget;

	UPROPERTY(EditDefaultsOnly, Category = "Torch|Input")
	TObjectPtr<UInputAction> ToggleTorchAction;

	UPROPERTY(EditAnywhere, Category = "Torch|Fuel", meta = (ClampMin = "0", ClampMax = "100"))
	float InitialTorchFuel = 100.f;

	UPROPERTY(EditAnywhere, Category = "Torch|Fuel", meta = (ClampMin = "0.01"))
	float TorchFuelPerSecond = 5.f;

	UPROPERTY(EditAnywhere, Category = "Torch|Light", meta = (ClampMin = "0"))
	float FullTorchIntensity = 3500.f;

	UPROPERTY(EditAnywhere, Category = "Torch|Light", meta = (ClampMin = "0"))
	float FullTorchRadius = 850.f;

	UPROPERTY(EditAnywhere, Category = "Torch|Light", meta = (ClampMin = "0"))
	float FullTorchEmissive = 8.f;

	float TorchFuel = 0.f;
	bool bTorchLit = false;
	void ToggleTorch();
	void UpdateTorchLight();
	UFUNCTION()
	void RefillAtCampfire();

	void StartSprint();
	void StopSprint();
	void Interact();
	bool bSprintKeyHeld = false;
	void UpdateSprintState();
};
