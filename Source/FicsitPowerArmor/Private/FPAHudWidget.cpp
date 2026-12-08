#include "FPAHudWidget.h"
#include "FPASettings.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	const FLinearColor FicsitOrange(0.98f, 0.40f, 0.05f, 1.f);
	const FLinearColor LowEnergyRed(0.85f, 0.08f, 0.05f, 1.f);
	const FLinearColor GridBlue(0.15f, 0.60f, 1.f, 1.f);

	void SetFontSize(UTextBlock* Text, int32 Size)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
	}
}

TSharedRef<SWidget> UFPAHudWidget::RebuildWidget()
{
	// A C++-only widget has no designer tree, so fill it in before Slate builds it.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UFPAHudWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EnergyBox"));
	BoxSlot = Root->AddChildToCanvas(Box);
	BoxSlot->SetAutoSize(true);
	// By default bottom left, above the equipment slots and the icon of the item in hand.
	ScreenPosition = FVector2D(-1.0, -1.0);
	SetScreenPosition(FFPASettings::Get().HudPosition);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EnergyLabel"));
	Label->SetText(LOCTEXT("HudLabel", "EXOSUIT"));
	Label->SetColorAndOpacity(FSlateColor(FicsitOrange));
	SetFontSize(Label, 11);
	Label->SetShadowOffset(FVector2D(1.f, 1.f));
	Box->AddChildToVerticalBox(Label);
	LabelText = Label;

	USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("EnergySize"));
	BarSize->SetWidthOverride(240.f);
	BarSize->SetHeightOverride(22.f);
	if (UVerticalBoxSlot* SizeSlot = Box->AddChildToVerticalBox(BarSize))
	{
		SizeSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("EnergyOverlay"));
	BarSize->AddChild(Overlay);

	EnergyBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("EnergyBar"));
	EnergyBar->SetFillColorAndOpacity(FicsitOrange);
	EnergyBar->SetPercent(0.f);
	if (UOverlaySlot* BarSlot = Overlay->AddChildToOverlay(EnergyBar))
	{
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetVerticalAlignment(VAlign_Fill);
	}

	EnergyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EnergyText"));
	EnergyText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	EnergyText->SetShadowOffset(FVector2D(1.f, 1.f));
	SetFontSize(EnergyText, 11);
	if (UOverlaySlot* TextSlot = Overlay->AddChildToOverlay(EnergyText))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}

	SpeedText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpeedText"));
	SpeedText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
	SpeedText->SetShadowOffset(FVector2D(1.f, 1.f));
	SetFontSize(SpeedText, 10);
	if (UVerticalBoxSlot* SpeedSlot = Box->AddChildToVerticalBox(SpeedText))
	{
		SpeedSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UFPAHudWidget::SetScreenPosition(const FVector2D& Position)
{
	if (!BoxSlot || Position == ScreenPosition)
	{
		return;
	}
	ScreenPosition = Position;
	// The same share for the anchor and the bar's own pivot: at 0 its left edge touches the screen's, at 1 its right edge.
	BoxSlot->SetAnchors(FAnchors(Position.X, Position.Y));
	BoxSlot->SetAlignment(Position);
	BoxSlot->SetPosition(FVector2D::ZeroVector);
}

void UFPAHudWidget::SetEnergy(float Energy, float MaxEnergy)
{
	if (!EnergyBar || !EnergyText)
	{
		return;
	}
	const float Fraction = MaxEnergy > 0.f ? FMath::Clamp(Energy / MaxEnergy, 0.f, 1.f) : 0.f;
	EnergyBar->SetPercent(Fraction);
	EnergyBar->SetFillColorAndOpacity(Fraction < 0.15f ? LowEnergyRed : FicsitOrange);
	EnergyText->SetText(FText::Format(LOCTEXT("HudEnergy", "{0} / {1} MJ"),
		FText::AsNumber(FMath::FloorToInt(Energy)), FText::AsNumber(FMath::RoundToInt(MaxEnergy))));
}

void UFPAHudWidget::SetGridPower(bool bOnGrid)
{
	if (!LabelText || bOnGrid == bShowsGridPower)
	{
		return;
	}
	bShowsGridPower = bOnGrid;
	LabelText->SetText(bOnGrid ? LOCTEXT("HudLabelGrid", "EXOSUIT - FLIGHT ON GRID POWER") : LOCTEXT("HudLabel", "EXOSUIT"));
	LabelText->SetColorAndOpacity(FSlateColor(bOnGrid ? GridBlue : FicsitOrange));
}

void UFPAHudWidget::SetSpeed(float Speed, float MaxSpeed)
{
	if (!SpeedText)
	{
		return;
	}
	// cm/s to m/s, one decimal.
	FNumberFormattingOptions OneDecimal;
	OneDecimal.MinimumFractionalDigits = 1;
	OneDecimal.MaximumFractionalDigits = 1;
	SpeedText->SetText(FText::Format(LOCTEXT("HudSpeed", "Speed {0} m/s  (top {1} m/s)"),
		FText::AsNumber(Speed / 100.f, &OneDecimal), FText::AsNumber(MaxSpeed / 100.f, &OneDecimal)));
}

#undef LOCTEXT_NAMESPACE
