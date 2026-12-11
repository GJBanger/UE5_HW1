#if WITH_EDITOR

#include "HWCampfire.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureCube.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "project_hse.h"

namespace
{
	constexpr TCHAR EnvironmentMap[] = TEXT("/Game/ThirdPerson/Lvl_ThirdPerson");

	template <typename T>
	T* FindEnvironmentActor(UWorld& World, const TCHAR* Label)
	{
		for (TActorIterator<T> Actor(&World); Actor; ++Actor)
		{
			if (Actor->GetActorLabel() == Label)
			{
				return *Actor;
			}
		}
		return nullptr;
	}

	template <typename T>
	T* GetEnvironmentActor(UWorld& World, const TCHAR* Label, const FVector& Location = FVector::ZeroVector)
	{
		if (T* Actor = FindEnvironmentActor<T>(World, Label))
		{
			return Actor;
		}

		T* Actor = Cast<T>(GEditor->AddActor(World.PersistentLevel, T::StaticClass(),
			FTransform(Location), true, RF_Transactional, false));
		if (Actor)
		{
			Actor->SetActorLabel(Label);
		}
		return Actor;
	}

	UMaterial* GetCampfireMaterial(const TCHAR* Name, const FLinearColor& Color, bool bEmissive)
	{
		const FString PackagePath = FString::Printf(TEXT("/Game/HW3/%s"), Name);
		if (FPackageName::DoesPackageExist(PackagePath))
		{
			return LoadObject<UMaterial>(nullptr, *(PackagePath + TEXT(".") + Name));
		}

		UPackage* Package = CreatePackage(*PackagePath);
		UMaterial* Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional);
		UMaterialExpressionConstant3Vector* Constant = NewObject<UMaterialExpressionConstant3Vector>(Material);
		Constant->Constant = Color;
		Constant->MaterialExpressionEditorX = -250;
		Material->GetExpressionCollection().AddExpression(Constant);
		if (bEmissive)
		{
			Material->SetShadingModel(MSM_Unlit);
			Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Constant);
		}
		else
		{
			Material->GetEditorOnlyData()->BaseColor.Connect(0, Constant);
			Material->GetEditorOnlyData()->Roughness.UseConstant = true;
			Material->GetEditorOnlyData()->Roughness.Constant = 0.95f;
		}

		Material->PostEditChange();
		FAssetRegistryModule::AssetCreated(Material);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Material, *Filename, SaveArgs) ? Material : nullptr;
	}

	bool ConfigureNightLighting(UWorld& World)
	{
		ADirectionalLight* Moon = GetEnvironmentActor<ADirectionalLight>(World, TEXT("DirectionalLight"));
		ASkyLight* Sky = GetEnvironmentActor<ASkyLight>(World, TEXT("SkyLight"));
		ASkyAtmosphere* Atmosphere = GetEnvironmentActor<ASkyAtmosphere>(World, TEXT("SkyAtmosphere"));
		AExponentialHeightFog* Fog = GetEnvironmentActor<AExponentialHeightFog>(World, TEXT("ExponentialHeightFog"));
		APostProcessVolume* Exposure = GetEnvironmentActor<APostProcessVolume>(World, TEXT("PostProcessVolume"));
		UTextureCube* NightCubemap = LoadObject<UTextureCube>(nullptr,
			TEXT("/Engine/EngineResources/GrayTextureCube.GrayTextureCube"));
		if (!Moon || !Sky || !Atmosphere || !Fog || !Exposure || !NightCubemap)
		{
			return false;
		}

		Moon->Modify();
		Moon->SetActorRotation(FRotator(-27.f, -115.f, 0.f));
		UDirectionalLightComponent* MoonLight = CastChecked<UDirectionalLightComponent>(Moon->GetLightComponent());
		MoonLight->Modify();
		MoonLight->SetMobility(EComponentMobility::Movable);
		MoonLight->SetIntensity(0.24f);
		MoonLight->SetLightColor(FLinearColor(0.55f, 0.7f, 1.f));
		MoonLight->SetAtmosphereSunLight(true);
		MoonLight->SetAtmosphereSunLightIndex(0);

		Sky->Modify();
		USkyLightComponent* Ambient = Sky->GetLightComponent();
		Ambient->Modify();
		Ambient->SetMobility(EComponentMobility::Movable);
		Ambient->SetRealTimeCapture(false);
		Ambient->SourceType = SLS_SpecifiedCubemap;
		Ambient->SetCubemap(NightCubemap);
		Ambient->SetIntensity(0.18f);
		Ambient->SetLightColor(FLinearColor(0.42f, 0.55f, 0.85f));

		Atmosphere->Modify();
		USkyAtmosphereComponent* Scattering = Atmosphere->GetComponent();
		Scattering->Modify();
		Scattering->SetSkyLuminanceFactor(FLinearColor(0.18f, 0.25f, 0.45f));
		Scattering->SetMieScatteringScale(0.35f);

		Fog->Modify();
		Fog->SetActorLocation(FVector::ZeroVector);
		UExponentialHeightFogComponent* Haze = Fog->GetComponent();
		Haze->Modify();
		Haze->SetFogDensity(0.018f);
		Haze->SetFogHeightFalloff(0.32f);
		Haze->SetFogInscatteringColor(FLinearColor(0.015f, 0.024f, 0.052f));
		Haze->SetFogMaxOpacity(0.32f);
		Haze->SetStartDistance(160.f);
		Haze->SetVolumetricFog(true);
		Haze->SetVolumetricFogDistance(4500.f);

		Exposure->Modify();
		Exposure->bUnbound = true;
		Exposure->Settings.bOverride_AutoExposureMethod = true;
		Exposure->Settings.AutoExposureMethod = AEM_Histogram;
		Exposure->Settings.bOverride_AutoExposureMinBrightness = true;
		Exposure->Settings.bOverride_AutoExposureMaxBrightness = true;
		Exposure->Settings.AutoExposureMinBrightness = -0.5f;
		Exposure->Settings.AutoExposureMaxBrightness = -0.5f;
		Exposure->Settings.bOverride_AutoExposureBias = true;
		Exposure->Settings.AutoExposureBias = 0.f;

		if (AStaticMeshActor* DaySky = FindEnvironmentActor<AStaticMeshActor>(World, TEXT("SM_SkySphere")))
		{
			DaySky->Modify();
			DaySky->GetStaticMeshComponent()->Modify();
			DaySky->GetStaticMeshComponent()->SetVisibility(false);
		}
		return true;
	}

	void SetupEnvironment()
	{
		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		if (!World || GEditor->PlayWorld || World->GetPackage()->GetName() != EnvironmentMap)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment requires Lvl_ThirdPerson outside Play."));
			return;
		}

		struct FCampfirePlacement
		{
			const TCHAR* Label;
			FVector2D Position;
		};
		const FCampfirePlacement Placements[] = {
			{ TEXT("HW3 Campfire Southwest"), FVector2D(700, -950) },
			{ TEXT("HW3 Campfire Northwest"), FVector2D(700, 850) },
			{ TEXT("HW3 Campfire East"), FVector2D(1510, 260) },
		};
		const AStaticMeshActor* Floor = FindEnvironmentActor<AStaticMeshActor>(*World, TEXT("Floor"));
		if (!Floor)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment could not find the arena floor."));
			return;
		}

		FVector FloorCenter;
		FVector FloorExtent;
		Floor->GetActorBounds(true, FloorCenter, FloorExtent);
		TArray<FBox> Obstacles;
		for (TActorIterator<AStaticMeshActor> Actor(World); Actor; ++Actor)
		{
			const UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
			if (*Actor != Floor && Mesh && Mesh->IsQueryCollisionEnabled() &&
				Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			{
				Obstacles.Add(Mesh->Bounds.GetBox());
			}
		}

		TArray<FVector, TInlineAllocator<3>> GroundLocations;
		for (const FCampfirePlacement& Placement : Placements)
		{
			const FVector Ground(Placement.Position, FloorCenter.Z + FloorExtent.Z);
			const FBox Clearance(Ground + FVector(-60, -60, 2), Ground + FVector(60, 60, 80));
			if (FMath::Abs(Ground.X - FloorCenter.X) + 60 > FloorExtent.X ||
				FMath::Abs(Ground.Y - FloorCenter.Y) + 60 > FloorExtent.Y ||
				Obstacles.ContainsByPredicate([&Clearance](const FBox& Bounds) { return Bounds.Intersect(Clearance); }))
			{
				UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment found an obstructed or missing floor at %s."), Placement.Label);
				return;
			}
			GroundLocations.Add(Ground);
		}

		UMaterial* Wood = GetCampfireMaterial(TEXT("M_CampfireWood"), FLinearColor(0.11f, 0.043f, 0.017f), false);
		UMaterial* Fire = GetCampfireMaterial(TEXT("M_CampfireFlame"), FLinearColor(7.f, 1.65f, 0.20f), true);
		if (!Wood || !Fire || !ConfigureNightLighting(*World))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment could not configure night lighting or campfire materials."));
			return;
		}

		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Placements); ++Index)
		{
			AHWCampfire* Campfire = GetEnvironmentActor<AHWCampfire>(*World, Placements[Index].Label, GroundLocations[Index]);
			if (!Campfire)
			{
				UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment could not place %s."), Placements[Index].Label);
				return;
			}

			Campfire->Modify();
			Campfire->SetActorLocation(GroundLocations[Index]);
			Campfire->SetFolderPath(TEXT("HW3"));
			Campfire->SetEnvironmentMaterials(Wood, Fire);
		}

		World->MarkPackageDirty();
		if (!FEditorFileUtils::SaveLevel(World->PersistentLevel))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupEnvironment could not save Lvl_ThirdPerson."));
			return;
		}

		UE_LOG(Logproject_hse, Display, TEXT("HW3.SetupEnvironment saved Lvl_ThirdPerson with three campfires."));
	}

	FAutoConsoleCommand SetupEnvironmentCommand(TEXT("HW3.SetupEnvironment"),
		TEXT("Configure the night environment and campfires in Lvl_ThirdPerson and save the level."),
		FConsoleCommandDelegate::CreateStatic(&SetupEnvironment));
}

#endif
