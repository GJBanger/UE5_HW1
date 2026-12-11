#if WITH_EDITOR

#include "HWCharacter.h"

#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "project_hse.h"

namespace
{
	bool SaveTorchSetupAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetPackage();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(),
			FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Asset, *Filename, Args);
	}

	bool EnsureTorchGrip(AHWCharacter& Defaults)
	{
		USkeletalMesh* Mesh = Defaults.GetMesh()->GetSkeletalMeshAsset();
		USkeleton* Skeleton = Mesh ? Mesh->GetSkeleton() : nullptr;
		const FName HandBone(TEXT("hand_r"));
		const FName SocketName(TEXT("TorchGrip_R"));
		if (!Skeleton || Mesh->GetRefSkeleton().FindBoneIndex(HandBone) == INDEX_NONE)
		{
			return false;
		}

		if (const USkeletalMeshSocket* Existing = Skeleton->FindSocket(SocketName))
		{
			return Existing->BoneName == HandBone &&
				(!Skeleton->GetPackage()->IsDirty() || SaveTorchSetupAsset(Skeleton));
		}

		Skeleton->Modify();
		USkeletalMeshSocket* Socket = NewObject<USkeletalMeshSocket>(Skeleton, NAME_None, RF_Transactional);
		Socket->SocketName = SocketName;
		Socket->BoneName = HandBone;
		Socket->RelativeLocation = FVector(-6.5, 1.5, -0.5);
		Socket->RelativeRotation = FRotationMatrix::MakeFromZ(FVector(-1.48, -1.19, 6.25)).Rotator();
		Skeleton->Sockets.Add(Socket);
		Skeleton->PostEditChange();
		Skeleton->MarkPackageDirty();
		return SaveTorchSetupAsset(Skeleton);
	}

	void SetupTorch()
	{
		if (!GEditor || GEditor->PlayWorld)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch requires the editor outside Play."));
			return;
		}

		UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr,
			TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter.BP_ThirdPersonCharacter"));
		AHWCharacter* Defaults = Blueprint && Blueprint->GeneratedClass
			? Cast<AHWCharacter>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
		const FObjectPropertyBase* ContextProperty = FindFProperty<FObjectPropertyBase>(
			AHWCharacter::StaticClass(), TEXT("DefaultMappingContext"));
		FObjectPropertyBase* ActionProperty = FindFProperty<FObjectPropertyBase>(
			AHWCharacter::StaticClass(), TEXT("ToggleTorchAction"));
		UInputMappingContext* Context = Defaults && ContextProperty
			? Cast<UInputMappingContext>(ContextProperty->GetObjectPropertyValue_InContainer(Defaults)) : nullptr;
		if (!Context || !ActionProperty)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch could not resolve the player Blueprint or its input settings."));
			return;
		}

		constexpr TCHAR ActionPackage[] = TEXT("/Game/Input/Actions/IA_ToggleTorch");
		UInputAction* Action = nullptr;
		if (FPackageName::DoesPackageExist(ActionPackage))
		{
			Action = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_ToggleTorch.IA_ToggleTorch"));
			if (!Action || Action->ValueType != EInputActionValueType::Boolean)
			{
				UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch requires IA_ToggleTorch to be a Digital input action."));
				return;
			}
		}

		bool bHasMapping = false;
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (Mapping.Key == EKeys::F)
			{
				if (!Action || Mapping.Action != Action)
				{
					UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch found F already assigned to %s in %s."),
						*GetNameSafe(Mapping.Action), *Context->GetName());
					return;
				}
				bHasMapping = true;
			}
		}

		if (!EnsureTorchGrip(*Defaults))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch could not set up TorchGrip_R on hand_r."));
			return;
		}

		if (!Action)
		{
			Action = NewObject<UInputAction>(CreatePackage(ActionPackage), TEXT("IA_ToggleTorch"),
				RF_Public | RF_Standalone | RF_Transactional);
			Action->ValueType = EInputActionValueType::Boolean;
			FAssetRegistryModule::AssetCreated(Action);
		}
		if (!FPackageName::DoesPackageExist(ActionPackage) && !SaveTorchSetupAsset(Action))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch could not save IA_ToggleTorch."));
			return;
		}

		if (!bHasMapping)
		{
			Context->Modify();
			Context->MapKey(Action, EKeys::F);
			Context->MarkPackageDirty();
		}
		if (Context->GetPackage()->IsDirty() && !SaveTorchSetupAsset(Context))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch could not save the mapping context."));
			return;
		}

		if (ActionProperty->GetObjectPropertyValue_InContainer(Defaults) != Action)
		{
			Defaults->Modify();
			Defaults->PreEditChange(ActionProperty);
			ActionProperty->SetObjectPropertyValue_InContainer(Defaults, Action);
			FPropertyChangedEvent Event(ActionProperty, EPropertyChangeType::ValueSet);
			Defaults->PostEditChangeProperty(Event);
			Blueprint->MarkPackageDirty();
		}
		if (Blueprint->GetPackage()->IsDirty() && !SaveTorchSetupAsset(Blueprint))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupTorch could not save the player Blueprint."));
			return;
		}

		UE_LOG(Logproject_hse, Display, TEXT("HW3.SetupTorch complete. F is mapped in %s."), *Context->GetName());
	}

	FAutoConsoleCommand SetupTorchCommand(TEXT("HW3.SetupTorch"),
		TEXT("Create and assign the player torch action and map it to F."), FConsoleCommandDelegate::CreateStatic(&SetupTorch));
}

#endif
