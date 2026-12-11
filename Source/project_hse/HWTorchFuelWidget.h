#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HWTorchFuelWidget.generated.h"

class UProgressBar;
class UTextBlock;

UCLASS()
class UHWTorchFuelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetFuel(float Fuel);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> Meter;

	float CurrentFuel = 0.f;
	int32 DisplayedFuel = INDEX_NONE;
};
