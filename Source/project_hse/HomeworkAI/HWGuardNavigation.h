#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "NavRelevantComponent.h"
#include "HWGuardNavigation.generated.h"

UCLASS()
class UHWCampfireArea : public UNavArea
{
	GENERATED_BODY()
};

UCLASS()
class UHWGuardNavigationFilter : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UHWGuardNavigationFilter();
};

UCLASS()
class UHWGuardExitFilter : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UHWGuardExitFilter();
};

UCLASS()
class UHWCampfireNavModifier : public UNavRelevantComponent
{
	GENERATED_BODY()

public:
	UHWCampfireNavModifier();
	static constexpr float GuardClearance = 35.f;

	virtual void CalcAndCacheBounds() const override;
	virtual void GetNavigationData(FNavigationRelevantData& Data) const override;
};
