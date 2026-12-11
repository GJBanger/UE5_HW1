#include "HWTorchFuelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

TSharedRef<SWidget> UHWTorchFuelWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.04f, 0.85f));
		Panel->SetPadding(FMargin(10.f, 5.f));
		WidgetTree->RootWidget = Panel;

		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Rows);
		Label = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = 14;
		Label->SetFont(Font);
		Rows->AddChildToVerticalBox(Label)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		Meter = WidgetTree->ConstructWidget<UProgressBar>();
		Meter->SetFillColorAndOpacity(FLinearColor(1.f, 0.36f, 0.07f));
		Rows->AddChildToVerticalBox(Meter);
		SetFuel(CurrentFuel);
	}

	return Super::RebuildWidget();
}

void UHWTorchFuelWidget::SetFuel(float Fuel)
{
	CurrentFuel = Fuel;
	if (Meter && Label)
	{
		Meter->SetPercent(Fuel / 100.f);
		const int32 Remaining = FMath::CeilToInt(Fuel);
		if (Remaining != DisplayedFuel)
		{
			DisplayedFuel = Remaining;
			Label->SetText(FText::Format(NSLOCTEXT("HW3", "TorchFuel", "Torch fuel  {0} / 100"), FText::AsNumber(Remaining)));
		}
	}
}
