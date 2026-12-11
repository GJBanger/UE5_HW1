#if WITH_EDITOR

#include "HomeworkAI/HWGuard.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSmoothStep.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "project_hse.h"

namespace
{
	template <typename T>
	T& AddGhostNode(UMaterial& Material, int32 X, int32 Y)
	{
		T* Node = NewObject<T>(&Material);
		Node->MaterialExpressionEditorX = X;
		Node->MaterialExpressionEditorY = Y;
		Material.GetExpressionCollection().AddExpression(Node);
		return *Node;
	}

	UMaterial* GetOrCreateGhostMaterial()
	{
		constexpr TCHAR PackageName[] = TEXT("/Game/HW3/M_Ghost");
		if (FPackageName::DoesPackageExist(PackageName))
		{
			return LoadObject<UMaterial>(nullptr, TEXT("/Game/HW3/M_Ghost.M_Ghost"));
		}

		UPackage* Package = CreatePackage(PackageName);
		UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_Ghost"), RF_Public | RF_Standalone | RF_Transactional);
		Material->BlendMode = BLEND_Translucent;
		Material->SetShadingModel(MSM_Unlit);

		auto& Color = AddGhostNode<UMaterialExpressionVectorParameter>(*Material, -850, -570);
		Color.ParameterName = TEXT("GhostColor");
		Color.DefaultValue = FLinearColor(0.06f, 0.9f, 1.15f);
		auto& HitColor = AddGhostNode<UMaterialExpressionConstant3Vector>(*Material, -850, -350);
		HitColor.Constant = FLinearColor(2.4f, 0.23f, 0.24f);
		auto& Damage = AddGhostNode<UMaterialExpressionScalarParameter>(*Material, -850, -180);
		Damage.ParameterName = TEXT("DamageAmount");
		auto& Tint = AddGhostNode<UMaterialExpressionLinearInterpolate>(*Material, -580, -530);
		Tint.A.Connect(0, &Color);
		Tint.B.Connect(0, &HitColor);
		Tint.Alpha.Connect(0, &Damage);

		auto& Rim = AddGhostNode<UMaterialExpressionFresnel>(*Material, -850, 30);
		Rim.Exponent = 3.f;
		Rim.BaseReflectFraction = 0.04f;
		auto& RimGlow = AddGhostNode<UMaterialExpressionLinearInterpolate>(*Material, -570, -220);
		RimGlow.ConstA = 0.52f;
		RimGlow.ConstB = 2.1f;
		RimGlow.Alpha.Connect(0, &Rim);
		auto& Emissive = AddGhostNode<UMaterialExpressionMultiply>(*Material, -290, -475);
		Emissive.A.Connect(0, &Tint);
		Emissive.B.Connect(0, &RimGlow);

		auto& Opacity = AddGhostNode<UMaterialExpressionScalarParameter>(*Material, -850, 210);
		Opacity.ParameterName = TEXT("Opacity");
		Opacity.DefaultValue = 0.38f;
		auto& RimOpacity = AddGhostNode<UMaterialExpressionMultiply>(*Material, -570, 40);
		RimOpacity.A.Connect(0, &Rim);
		RimOpacity.ConstB = 0.28f;
		auto& BodyOpacity = AddGhostNode<UMaterialExpressionAdd>(*Material, -300, 75);
		BodyOpacity.A.Connect(0, &Opacity);
		BodyOpacity.B.Connect(0, &RimOpacity);

		auto& Noise = AddGhostNode<UMaterialExpressionNoise>(*Material, -850, 430);
		Noise.NoiseFunction = NOISEFUNCTION_GradientTex3D;
		Noise.Scale = 0.085f;
		Noise.Levels = 2;
		Noise.Quality = 1;
		Noise.OutputMin = 0.f;
		Noise.OutputMax = 1.f;
		auto& Dissolve = AddGhostNode<UMaterialExpressionScalarParameter>(*Material, -850, 765);
		Dissolve.ParameterName = TEXT("DissolveAmount");
		auto& Threshold = AddGhostNode<UMaterialExpressionLinearInterpolate>(*Material, -575, 675);
		Threshold.ConstA = -0.15f;
		Threshold.ConstB = 1.1f;
		Threshold.Alpha.Connect(0, &Dissolve);
		auto& Remaining = AddGhostNode<UMaterialExpressionSubtract>(*Material, -335, 565);
		Remaining.A.Connect(0, &Noise);
		Remaining.B.Connect(0, &Threshold);
		auto& SoftEdge = AddGhostNode<UMaterialExpressionSmoothStep>(*Material, -120, 505);
		SoftEdge.ConstMax = 0.12f;
		SoftEdge.Value.Connect(0, &Remaining);
		auto& FinalOpacity = AddGhostNode<UMaterialExpressionMultiply>(*Material, 80, 110);
		FinalOpacity.A.Connect(0, &BodyOpacity);
		FinalOpacity.B.Connect(0, &SoftEdge);

		Material->GetEditorOnlyData()->EmissiveColor.Connect(0, &Emissive);
		Material->GetEditorOnlyData()->Opacity.Connect(0, &FinalOpacity);
		Material->PostEditChange();
		FAssetRegistryModule::AssetCreated(Material);

		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Material, *Filename, SaveArgs) ? Material : nullptr;
	}

	void SetupGhost()
	{
		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		if (!World || GEditor->PlayWorld || World->GetPackage()->GetName() != TEXT("/Game/ThirdPerson/Lvl_ThirdPerson"))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupGhost requires Lvl_ThirdPerson outside Play."));
			return;
		}

		UMaterial* Material = GetOrCreateGhostMaterial();
		if (!Material)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupGhost could not load or save M_Ghost."));
			return;
		}

		int32 GuardCount = 0;
		bool bNeedsSave = false;
		for (TActorIterator<AHWGuard> Guard(World); Guard; ++Guard)
		{
			bNeedsSave |= Guard->SetGhostMaterial(Material);
			++GuardCount;
		}
		if (GuardCount == 0)
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupGhost found no HWGuard actors."));
			return;
		}
		if (bNeedsSave && !FEditorFileUtils::SaveLevel(World->PersistentLevel))
		{
			UE_LOG(Logproject_hse, Error, TEXT("HW3.SetupGhost could not save the guard assignment."));
			return;
		}

		UE_LOG(Logproject_hse, Display, TEXT("HW3.SetupGhost configured %d existing guard(s)."), GuardCount);
	}

	FAutoConsoleCommand SetupGhostCommand(TEXT("HW3.SetupGhost"),
		TEXT("Create M_Ghost and apply it to the existing guards in Lvl_ThirdPerson."),
		FConsoleCommandDelegate::CreateStatic(&SetupGhost));
}

#endif
