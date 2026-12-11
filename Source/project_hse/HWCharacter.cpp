#include "HWCharacter.h"
#include "HWCampfire.h"
#include "HWTorchFuelWidget.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float TorchCapacity = 100.f;
	const FName TorchGripSocket(TEXT("TorchGrip_R"));
	const FName TorchEmissiveParameter(TEXT("EmissiveIntensity"));
}

AHWCharacter::AHWCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->JumpZVelocity = 700.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	TorchMount = CreateDefaultSubobject<USceneComponent>(TEXT("TorchMount"));
	TorchMount->SetupAttachment(GetMesh(), TorchGripSocket);

	TorchHandle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchHandle"));
	TorchHandle->SetupAttachment(TorchMount);
	TorchHandle->SetRelativeLocation(FVector(0.f, 0.f, 9.f));
	TorchHandle->SetRelativeScale3D(FVector(0.036f, 0.036f, 0.42f));
	TorchHandle->SetCollisionProfileName(TEXT("NoCollision"));
	TorchHandle->SetCanEverAffectNavigation(false);

	TorchHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchHead"));
	TorchHead->SetupAttachment(TorchMount);
	TorchHead->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	TorchHead->SetRelativeScale3D(FVector(0.095f, 0.095f, 0.13f));
	TorchHead->SetCollisionProfileName(TEXT("NoCollision"));
	TorchHead->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> HandleMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HeadMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	TorchHandle->SetStaticMesh(HandleMesh.Object);
	TorchHead->SetStaticMesh(HeadMesh.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> HeadMaterial(TEXT("/Game/HW3/M_TorchHead.M_TorchHead"));
	TorchHead->SetMaterial(0, HeadMaterial.Object);

	TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
	TorchLight->SetupAttachment(TorchMount);
	TorchLight->SetRelativeLocation(FVector(0.f, 0.f, 39.f));
	TorchLight->SetMobility(EComponentMobility::Movable);
	TorchLight->SetLightColor(FLinearColor(1.f, 0.58f, 0.24f));
	TorchLight->SetVisibility(false);
}

void AHWCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}

	Stamina = MaxStamina;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	TorchFuel = FMath::Clamp(InitialTorchFuel, 0.f, TorchCapacity);
	TorchHeadMID = TorchHead->CreateDynamicMaterialInstance(0);
	OnInteract.AddUniqueDynamic(this, &AHWCharacter::RefillAtCampfire);
	UpdateTorchLight();
}

void AHWCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (TorchFuelWidget)
	{
		TorchFuelWidget->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void AHWCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsSprinting)
	{
		Stamina = FMath::Max(0.f, Stamina - StaminaDrainRate * DeltaTime);
		if (Stamina <= 0.f)
		{
			UpdateSprintState();
		}
	}
	else
	{
		Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenRate * DeltaTime);
	}

	if (bTorchLit)
	{
		TorchFuel = FMath::Max(0.f, TorchFuel - FMath::Max(0.01f, TorchFuelPerSecond) * DeltaTime);
		bTorchLit = TorchFuel > 0.f;
		UpdateTorchLight();
	}
}

void AHWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!TorchFuelWidget && PC && PC->IsLocalController())
	{
		TorchFuelWidget = CreateWidget<UHWTorchFuelWidget>(PC, UHWTorchFuelWidget::StaticClass());
		if (TorchFuelWidget && TorchFuelWidget->AddToPlayerScreen())
		{
			TorchFuelWidget->SetAnchorsInViewport(FAnchors(0.f, 1.f));
			TorchFuelWidget->SetAlignmentInViewport(FVector2D(0.f, 1.f));
			TorchFuelWidget->SetPositionInViewport(FVector2D(24.f, -24.f), false);
			TorchFuelWidget->SetDesiredSizeInViewport(FVector2D(205.f, 46.f));
			TorchFuelWidget->SetFuel(TorchFuel);
		}
	}

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (LookAction)
		{
			UE_LOG(LogTemp, Warning, TEXT("LookAction УСПЕШНО ЗАГРУЖЕН"));
			EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHWCharacter::Look);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("ОШИБКА: LookAction РАВЕН NULL!"));
		}
		EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &AHWCharacter::StartSprint);
		EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHWCharacter::StopSprint);
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &AHWCharacter::Interact);
		if (ToggleTorchAction)
		{
			EIC->BindAction(ToggleTorchAction, ETriggerEvent::Started, this, &AHWCharacter::ToggleTorch);
		}
		if (MoveAction)
		{
			EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHWCharacter::Move);
		}
		if (LookAction)
		{
			EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHWCharacter::Look);
		}
	}
}

void AHWCharacter::ToggleTorch()
{
	bTorchLit = !bTorchLit && TorchFuel > 0.f;
	UpdateTorchLight();
}

void AHWCharacter::UpdateTorchLight()
{
	const float FuelFraction = bTorchLit ? TorchFuel / TorchCapacity : 0.f;
	TorchLight->SetIntensity(FullTorchIntensity * FuelFraction);
	TorchLight->SetAttenuationRadius(FullTorchRadius * FuelFraction);
	TorchLight->SetVisibility(bTorchLit);
	if (TorchHeadMID)
	{
		TorchHeadMID->SetScalarParameterValue(TorchEmissiveParameter, FullTorchEmissive * FuelFraction);
	}
	if (TorchFuelWidget)
	{
		TorchFuelWidget->SetFuel(TorchFuel);
	}
}

float AHWCharacter::GetTorchLightRadius() const
{
	return bTorchLit ? TorchLight->AttenuationRadius : 0.f;
}

FVector AHWCharacter::GetTorchLightLocation() const
{
	return TorchLight->GetComponentLocation();
}

void AHWCharacter::RefillTorch(float Amount)
{
	if (Amount > 0.f)
	{
		TorchFuel = FMath::Min(TorchCapacity, TorchFuel + Amount);
		UpdateTorchLight();
	}
}

void AHWCharacter::RefillAtCampfire()
{
	const FVector Location = GetActorLocation();
	for (TActorIterator<AHWCampfire> Campfire(GetWorld()); Campfire; ++Campfire)
	{
		if (Campfire->IsInInteractionRange(Location))
		{
			RefillTorch(TorchCapacity);
			return;
		}
	}
}

void AHWCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(ForwardDirection, MovementVector.X);
		AddMovementInput(RightDirection, MovementVector.Y);
	}
}

void AHWCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void AHWCharacter::StartSprint()
{
	bSprintKeyHeld = true;
	UpdateSprintState();
}

void AHWCharacter::StopSprint()
{
	bSprintKeyHeld = false;
	UpdateSprintState();
}

void AHWCharacter::UpdateSprintState()
{
	const bool bNewSprinting = bSprintKeyHeld && Stamina > 0.f;

	if (bNewSprinting != bIsSprinting)
	{
		bIsSprinting = bNewSprinting;
		GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
	}
}

void AHWCharacter::Interact()
{
	OnInteract.Broadcast();
}
