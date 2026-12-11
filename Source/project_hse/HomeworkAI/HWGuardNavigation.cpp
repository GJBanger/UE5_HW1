#include "HWGuardNavigation.h"

#include "HWCampfire.h"
#include "AI/Navigation/NavigationRelevantData.h"
#include "AI/NavigationModifier.h"

UHWGuardNavigationFilter::UHWGuardNavigationFilter()
{
	AddExcludedArea(UHWCampfireArea::StaticClass());
}

UHWGuardExitFilter::UHWGuardExitFilter()
{
	AddTravelCostOverride(UHWCampfireArea::StaticClass(), 20.f);
}

UHWCampfireNavModifier::UHWCampfireNavModifier()
{
	bAttachToOwnersRoot = false;
}

void UHWCampfireNavModifier::CalcAndCacheBounds() const
{
	Bounds = FBox(ForceInit);
	if (const AHWCampfire* Campfire = Cast<AHWCampfire>(GetOwner()))
	{
		const float Radius = Campfire->GetSafeZoneRadius();
		Bounds = FBox::BuildAABB(Campfire->GetActorLocation(),
			FVector(Radius + GuardClearance, Radius + GuardClearance, Radius));
	}
}

void UHWCampfireNavModifier::GetNavigationData(FNavigationRelevantData& Data) const
{
	if (const AHWCampfire* Campfire = Cast<AHWCampfire>(GetOwner()))
	{
		const float Radius = Campfire->GetSafeZoneRadius();
		if (Radius > 0.f)
		{
			Data.Modifiers.Add(FAreaNavModifier(Radius + GuardClearance, Radius,
				FTransform(Campfire->GetActorLocation()), UHWCampfireArea::StaticClass()));
		}
	}
}
