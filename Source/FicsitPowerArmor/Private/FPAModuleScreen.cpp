#include "FPAModuleScreen.h"
#include "FPASettings.h"
#include "FPAPowerArmor.h"
#include "FPAContent.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "Resources/FGItemDescriptor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	const FLinearColor ScreenAccent(0.98f, 0.40f, 0.05f, 1.f);
	const FLinearColor PanelColor(0.02f, 0.02f, 0.025f, 0.94f);
	const FLinearColor MutedText(0.65f, 0.65f, 0.65f, 1.f);
	const FLinearColor StatusYellow(1.f, 0.85f, 0.3f, 1.f);
	constexpr float CellSize = 72.f;
	constexpr int32 InventoryColumns = 12;
	constexpr int32 SlotColumns = 12;
	constexpr int32 FuelColumns = 14;

	void StyleText(UTextBlock* Text, int32 Size, const FLinearColor& Color)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(FVector2D(1.f, 1.f));
	}

	FText FormatNumber(float Value, int32 Decimals)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = Decimals;
		return FText::AsNumber(Value, &Options);
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void UFPACellButton::Init(int32 InSlotIndex, TSubclassOf<UFPAModuleDescriptor> InModule, FFPAOnCellClicked InOnClicked)
{
	SlotIndex = InSlotIndex;
	Module = InModule;
	OnCellClicked = InOnClicked;
	OnClicked.AddUniqueDynamic(this, &UFPACellButton::HandleClicked);
}

void UFPACellButton::HandleClicked()
{
	OnCellClicked.ExecuteIfBound(this);
}

// ---------------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> UFPAModuleScreen::RebuildWidget()
{
	// A C++-only widget has no designer tree, so fill it in before Slate builds it.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UFPAModuleScreen::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(PanelColor);
	Panel->SetPadding(FMargin(24.f, 20.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	// Never taller than the screen: past that the contents scroll (see FitToScreen).
	HeightLimit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HeightLimit"));
	Panel->SetContent(HeightLimit);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	HeightLimit->SetContent(Scroll);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Scroll->AddChild(Column);

	auto AddText = [this, Column](const FName Name, const FText& Text, int32 Size, const FLinearColor& Color, float TopPadding)
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Block->SetText(Text);
		StyleText(Block, Size, Color);
		if (UVerticalBoxSlot* TextSlot = Column->AddChildToVerticalBox(Block))
		{
			TextSlot->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
		}
		return Block;
	};

	AddText(TEXT("Title"), LOCTEXT("ScreenTitle", "EXOSUIT MODULES"), 20, ScreenAccent, 0.f);
	StatsText = AddText(TEXT("Stats"), FText::GetEmpty(), 12, FLinearColor::White, 6.f);

	AddText(TEXT("SlotsLabel"), LOCTEXT("SlotsLabel", "INSTALLED  -  click a module to take it out"), 11, MutedText, 18.f);
	SlotsBox = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("Slots"));
	SlotsBox->SetSlotPadding(FMargin(3.f));
	if (UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(SlotsBox))
	{
		BoxSlot->SetPadding(FMargin(-3.f, 3.f, 0.f, 0.f));
	}

	AddText(TEXT("InventoryLabel"), LOCTEXT("InventoryLabel", "IN YOUR INVENTORY  -  click a module to install it"), 11, MutedText, 18.f);
	InventoryGrid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("Inventory"));
	InventoryGrid->SetSlotPadding(FMargin(3.f));
	if (UVerticalBoxSlot* GridSlot = Column->AddChildToVerticalBox(InventoryGrid))
	{
		GridSlot->SetPadding(FMargin(-3.f, 3.f, 0.f, 0.f));
	}
	InventoryEmptyText = AddText(TEXT("InventoryEmpty"),
		LOCTEXT("InventoryEmpty", "No modules in your inventory. Craft them at the Equipment Workshop."), 12, MutedText, 6.f);

	FuelLabel = AddText(TEXT("FuelLabel"),
		LOCTEXT("FuelLabel", "FUEL GENERATOR FUELS  -  click a fuel to turn it on or off (with several on, the weakest burns first)"), 11, MutedText, 18.f);
	FuelGrid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("Fuels"));
	FuelGrid->SetSlotPadding(FMargin(3.f));
	if (UVerticalBoxSlot* FuelSlot = Column->AddChildToVerticalBox(FuelGrid))
	{
		FuelSlot->SetPadding(FMargin(-3.f, 3.f, 0.f, 0.f));
	}

	StatusText = AddText(TEXT("Status"), FText::GetEmpty(), 12, StatusYellow, 14.f);

	// Footer: hint on the left, close button on the right.
	UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Footer"));
	if (UVerticalBoxSlot* FooterSlot = Column->AddChildToVerticalBox(Footer))
	{
		FooterSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	}
	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Hint"));
	Hint->SetText(FText::Format(LOCTEXT("CloseHint", "{0} or Esc to close"), CloseKey.GetDisplayName()));
	StyleText(Hint, 11, MutedText);
	if (UHorizontalBoxSlot* HintSlot = Footer->AddChildToHorizontalBox(Hint))
	{
		HintSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HintSlot->SetVerticalAlignment(VAlign_Center);
	}
	UButton* CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Close"));
	UTextBlock* CloseLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CloseLabel"));
	CloseLabel->SetText(LOCTEXT("Close", "Close"));
	StyleText(CloseLabel, 12, FLinearColor::Black);
	CloseLabel->SetShadowOffset(FVector2D::ZeroVector);
	CloseButton->SetContent(CloseLabel);
	CloseButton->OnClicked.AddUniqueDynamic(this, &UFPAModuleScreen::HandleCloseClicked);
	Footer->AddChildToHorizontalBox(CloseButton);
}

UWidget* UFPAModuleScreen::MakeCell(UFPACellButton*& OutButton, TSubclassOf<UFPAModuleDescriptor> Module, int32 Count, bool bEmptySlot)
{
	OutButton = WidgetTree->ConstructWidget<UFPACellButton>(UFPACellButton::StaticClass());

	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(CellSize);
	Size->SetHeightOverride(CellSize);
	OutButton->SetContent(Size);

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Size->SetContent(Overlay);

	if (Module)
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* Texture = UFGItemDescriptor::GetSmallIcon(Module))
		{
			Icon->SetBrushFromTexture(Texture);
		}
		if (UOverlaySlot* IconSlot = Overlay->AddChildToOverlay(Icon))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
		}
		// The numbers at the Mk this world's MAM research has reached, so upgrades show up here.
		const UFPAModuleDescriptor* Defaults = Module->GetDefaultObject<UFPAModuleDescriptor>();
		const FFPAResearchEffect* Research = Suit.IsValid() ? &Suit->GetResearch() : nullptr;
		const int32 Mk = Research ? UFPAModuleDescriptor::GetMkLevel(Defaults, *Research) : 1;
		OutButton->SetToolTipText(FText::Format(LOCTEXT("CellTooltip", "{0}  (Mk.{1})\n{2}"),
			UFGItemDescriptor::GetItemName(Module), FText::AsNumber(Mk), UFPAModuleDescriptor::GetStatsTextFor(Defaults, Research)));
	}
	else if (bEmptySlot)
	{
		UTextBlock* Empty = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Empty->SetText(LOCTEXT("EmptySlot", "empty"));
		StyleText(Empty, 11, MutedText);
		if (UOverlaySlot* EmptySlot = Overlay->AddChildToOverlay(Empty))
		{
			EmptySlot->SetHorizontalAlignment(HAlign_Center);
			EmptySlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	if (Count > 0)
	{
		UTextBlock* CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CountText->SetText(FText::AsNumber(Count));
		StyleText(CountText, 12, FLinearColor::White);
		if (UOverlaySlot* CountSlot = Overlay->AddChildToOverlay(CountText))
		{
			CountSlot->SetHorizontalAlignment(HAlign_Right);
			CountSlot->SetVerticalAlignment(VAlign_Bottom);
		}
	}
	return OutButton;
}

UWidget* UFPAModuleScreen::MakeFuelCell(UFPACellButton*& OutButton, TSubclassOf<UFGItemDescriptor> Fuel, int32 Count, bool bEnabled, float Efficiency)
{
	OutButton = WidgetTree->ConstructWidget<UFPACellButton>(UFPACellButton::StaticClass());

	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(CellSize);
	Size->SetHeightOverride(CellSize);
	OutButton->SetContent(Size);

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Size->SetContent(Overlay);

	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Texture = UFGItemDescriptor::GetSmallIcon(Fuel))
	{
		Icon->SetBrushFromTexture(Texture);
	}
	Icon->SetRenderOpacity(bEnabled ? 1.f : 0.3f);
	if (UOverlaySlot* IconSlot = Overlay->AddChildToOverlay(Icon))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UTextBlock* State = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	State->SetText(bEnabled ? LOCTEXT("FuelOn", "ON") : LOCTEXT("FuelOff", "OFF"));
	StyleText(State, 10, bEnabled ? FLinearColor(0.3f, 1.f, 0.3f, 1.f) : FLinearColor(1.f, 0.3f, 0.3f, 1.f));
	if (UOverlaySlot* StateSlot = Overlay->AddChildToOverlay(State))
	{
		StateSlot->SetHorizontalAlignment(HAlign_Left);
		StateSlot->SetVerticalAlignment(VAlign_Top);
	}

	if (Count > 0)
	{
		UTextBlock* CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CountText->SetText(FText::AsNumber(Count));
		StyleText(CountText, 12, FLinearColor::White);
		if (UOverlaySlot* CountSlot = Overlay->AddChildToOverlay(CountText))
		{
			CountSlot->SetHorizontalAlignment(HAlign_Right);
			CountSlot->SetVerticalAlignment(VAlign_Bottom);
		}
	}

	const float FuelEnergy = UFGItemDescriptor::GetEnergyValue(Fuel);
	OutButton->SetToolTipText(FText::Format(LOCTEXT("FuelTooltip", "{0}\n{1} MJ each, {2} MJ into the suit\nYou carry {3}\n{4}"),
		UFGItemDescriptor::GetItemName(Fuel), FormatNumber(FuelEnergy, 0), FormatNumber(FuelEnergy * Efficiency, 0), FText::AsNumber(Count),
		bEnabled ? LOCTEXT("FuelOnHint", "On: the Fuel Generator burns it. Click to turn it off.")
			: LOCTEXT("FuelOffHint", "Off: the Fuel Generator leaves it alone. Click to turn it on.")));
	return OutButton;
}

// ---------------------------------------------------------------------------------------------------------------------

void UFPAModuleScreen::Open(AFPAPowerArmor* InSuit, FKey InCloseKey)
{
	Suit = InSuit;
	CloseKey = InCloseKey;
	bIsOpen = true;

	AddToViewport(50);
	SetIsFocusable(true);
	FitToScreen();
	Refresh(true);

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(true);
	}
}

void UFPAModuleScreen::Close()
{
	if (!bIsOpen)
	{
		return;
	}
	bIsOpen = false;
	RemoveFromParent();
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void UFPAModuleScreen::HandleCloseClicked()
{
	if (AFPAPowerArmor* SuitPtr = Suit.Get())
	{
		SuitPtr->ToggleModuleScreen();
	}
	else
	{
		Close();
	}
}

FReply UFPAModuleScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == CloseKey)
	{
		HandleCloseClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UFPAModuleScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	FitToScreen();
	Refresh(false);
}

// ---------------------------------------------------------------------------------------------------------------------

UFGInventoryComponent* UFPAModuleScreen::GetWearerInventory() const
{
	const AFGCharacterPlayer* Wearer = Suit.IsValid() ? Suit->GetInstigatorCharacter() : nullptr;
	return Wearer ? Wearer->GetInventory() : nullptr;
}

FString UFPAModuleScreen::MakeSignature() const
{
	FString Signature;
	const AFPAPowerArmor* SuitPtr = Suit.Get();
	if (!SuitPtr)
	{
		return Signature;
	}
	for (const TSubclassOf<UFPAModuleDescriptor>& Module : SuitPtr->GetModules())
	{
		Signature += Module ? Module->GetName() : TEXT("-");
		Signature += TEXT(",");
	}
	Signature += TEXT("|");
	if (const UFGInventoryComponent* Inventory = GetWearerInventory())
	{
		TArray<FInventoryStack> Stacks;
		Inventory->GetInventoryStacks(Stacks);
		for (const FInventoryStack& Stack : Stacks)
		{
			if (Stack.Item.GetItemClass() && Stack.Item.GetItemClass()->IsChildOf(UFPAModuleDescriptor::StaticClass()))
			{
				Signature += FString::Printf(TEXT("%s:%d,"), *Stack.Item.GetItemClass()->GetName(), Stack.NumItems);
			}
		}
	}
	// Research, so tooltips pick up a finished MAM upgrade.
	const FFPAResearchEffect& R = SuitPtr->GetResearch();
	Signature += FString::Printf(TEXT("|%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g"), R.EnergyCostReduction, R.BatteryBoost, R.CapacitorBoost,
		R.GeneratorRateBoost, R.GeneratorEfficiency, R.SprintSpeed, R.WalkSpeed, R.JumpHeight, R.FallEfficiency,
		R.ArmorPerPlate, R.ArmorCap, R.GasEfficiency, R.RadiationEfficiency, R.ShieldEfficiency, R.RepairRateBoost, R.BaseCapacity);
	Signature += FString::Printf(TEXT("|%g,%g,%g"), R.JetpackThrust, R.JetpackFuelEfficiency, R.JetpackRefill);
	// The mod's settings change the tooltips' numbers too.
	Signature += FString::Printf(TEXT("|%d,%d"), FFPASettings::GetShown().EnergyLevel, FFPASettings::GetShown().SpeedLevel);

	// Fuel Generator fuels: whether the row shows, each fuel's on/off state and how many are carried.
	Signature += TEXT("|");
	if (SuitPtr->GetStats().GeneratorRate > 0.f)
	{
		const UFGInventoryComponent* Inventory = GetWearerInventory();
		for (const TSubclassOf<UFGItemDescriptor>& Fuel : FFPAContent::GetGeneratorFuels())
		{
			Signature += FString::Printf(TEXT("%d:%d,"), SuitPtr->IsFuelEnabled(Fuel) ? 1 : 0, Inventory ? Inventory->GetNumItems(Fuel) : 0);
		}
	}
	return Signature;
}

void UFPAModuleScreen::Refresh(bool bForce)
{
	AFPAPowerArmor* SuitPtr = Suit.Get();
	if (!SuitPtr || !SlotsBox || !InventoryGrid)
	{
		return;
	}

	const FFPASuitStats Stats = SuitPtr->GetStats();
	FText StatsLine = FText::Format(LOCTEXT("ScreenStats", "Energy {0} / {1} MJ    Recharge {2} MJ/s    Drain {3} MJ/s"),
		FormatNumber(FMath::FloorToFloat(SuitPtr->GetEnergy()), 0), FormatNumber(Stats.MaxEnergy, 0),
		FormatNumber(Stats.RechargeRate, 2), FormatNumber(Stats.Drain, 2));
	if (Stats.GeneratorRate > 0.f)
	{
		const TSubclassOf<UFGItemDescriptor> Fuel = SuitPtr->GetBurningFuel();
		const FText GeneratorLine = Fuel
			? FText::Format(LOCTEXT("GeneratorBurning", "Fuel Generator: burning {0} (up to {1} MJ/s)"),
				UFGItemDescriptor::GetItemName(Fuel), FormatNumber(Stats.GeneratorRate, 1))
			: LOCTEXT("GeneratorIdle", "Fuel Generator: idle (suit full, or none of the fuels turned on below are in your inventory)");
		StatsLine = FText::Format(LOCTEXT("StatsWithGenerator", "{0}\n{1}"), StatsLine, GeneratorLine);
	}
	TArray<FText> Protection;
	if (Stats.DamageReduction > 0.f)
	{
		Protection.Add(FText::Format(LOCTEXT("ProtArmor", "plating -{0}% damage"), FormatNumber(Stats.DamageReduction * 100.f, 0)));
	}
	if (Stats.bBlocksGas)
	{
		Protection.Add(LOCTEXT("ProtGas", "gas"));
	}
	if (Stats.bBlocksRadiation)
	{
		Protection.Add(LOCTEXT("ProtRadiation", "radiation"));
	}
	if (Stats.ShieldEnergyPerDamage > 0.f)
	{
		Protection.Add(LOCTEXT("ProtShield", "energy shield"));
	}
	if (Stats.RepairRate > 0.f)
	{
		Protection.Add(FText::Format(LOCTEXT("ProtRepair", "auto-repair {0} HP/s"), FormatNumber(Stats.RepairRate, 1)));
	}
	if (Protection.Num() > 0)
	{
		StatsLine = FText::Format(LOCTEXT("StatsWithProtection", "{0}\nProtection: {1}"), StatsLine,
			FText::Join(FText::FromString(TEXT(", ")), Protection));
	}
	StatsText->SetText(StatsLine);

	const FString Signature = MakeSignature();
	if (!bForce && Signature == LastSignature)
	{
		return;
	}
	LastSignature = Signature;

	// Installed slots.
	SlotsBox->ClearChildren();
	const TArray<TSubclassOf<UFPAModuleDescriptor>>& Modules = SuitPtr->GetModules();
	for (int32 Index = 0; Index < Modules.Num(); ++Index)
	{
		UFPACellButton* Button = nullptr;
		UWidget* Cell = MakeCell(Button, Modules[Index], 0, true);
		Button->Init(Index, Modules[Index], FFPAOnCellClicked::CreateUObject(this, &UFPAModuleScreen::OnSlotClicked));
		// Rows of SlotColumns, so research that adds slots wraps instead of widening the screen.
		SlotsBox->AddChildToUniformGrid(Cell, Index / SlotColumns, Index % SlotColumns);
	}

	// Module items in the wearer's inventory, one cell per type with its total count.
	InventoryGrid->ClearChildren();
	TMap<UClass*, int32> Counts;
	TArray<UClass*> Order;
	if (const UFGInventoryComponent* Inventory = GetWearerInventory())
	{
		TArray<FInventoryStack> Stacks;
		Inventory->GetInventoryStacks(Stacks);
		for (const FInventoryStack& Stack : Stacks)
		{
			const TSubclassOf<UFGItemDescriptor> ItemClass = Stack.Item.GetItemClass();
			if (ItemClass && ItemClass->IsChildOf(UFPAModuleDescriptor::StaticClass()))
			{
				UClass* Module = *ItemClass;
				if (!Counts.Contains(Module))
				{
					Order.Add(Module);
				}
				Counts.FindOrAdd(Module) += Stack.NumItems;
			}
		}
	}
	for (int32 Index = 0; Index < Order.Num(); ++Index)
	{
		UFPACellButton* Button = nullptr;
		UWidget* Cell = MakeCell(Button, Order[Index], Counts[Order[Index]], false);
		Button->Init(INDEX_NONE, Order[Index], FFPAOnCellClicked::CreateUObject(this, &UFPAModuleScreen::OnInventoryClicked));
		InventoryGrid->AddChildToUniformGrid(Cell, Index / InventoryColumns, Index % InventoryColumns);
	}
	InventoryEmptyText->SetVisibility(Order.Num() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// Fuel Generator fuels: every fuel it can burn, whether carried or not, so any can be turned on ahead of time.
	FuelGrid->ClearChildren();
	const bool bHasGenerator = Stats.GeneratorRate > 0.f;
	FuelLabel->SetVisibility(bHasGenerator ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FuelGrid->SetVisibility(bHasGenerator ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bHasGenerator)
	{
		const UFGInventoryComponent* Inventory = GetWearerInventory();
		const TArray<TSubclassOf<UFGItemDescriptor>>& Fuels = FFPAContent::GetGeneratorFuels();
		for (int32 Index = 0; Index < Fuels.Num(); ++Index)
		{
			UFPACellButton* Button = nullptr;
			UWidget* Cell = MakeFuelCell(Button, Fuels[Index], Inventory ? Inventory->GetNumItems(Fuels[Index]) : 0,
				SuitPtr->IsFuelEnabled(Fuels[Index]), Stats.GeneratorEfficiency);
			Button->Init(INDEX_NONE, nullptr, FFPAOnCellClicked::CreateUObject(this, &UFPAModuleScreen::OnFuelClicked));
			Button->Fuel = Fuels[Index];
			FuelGrid->AddChildToUniformGrid(Cell, Index / FuelColumns, Index % FuelColumns);
		}
	}
}

void UFPAModuleScreen::OnFuelClicked(UFPACellButton* Cell)
{
	AFPAPowerArmor* SuitPtr = Suit.Get();
	if (!SuitPtr || !Cell || !Cell->Fuel)
	{
		return;
	}
	SetStatus(FText::GetEmpty());
	SuitPtr->RequestSetFuelEnabled(Cell->Fuel, !SuitPtr->IsFuelEnabled(Cell->Fuel));
}

void UFPAModuleScreen::OnSlotClicked(UFPACellButton* Cell)
{
	AFPAPowerArmor* SuitPtr = Suit.Get();
	if (!SuitPtr || !Cell || !Cell->Module)
	{
		return;
	}
	const UFGInventoryComponent* Inventory = GetWearerInventory();
	if (Inventory && !Inventory->HasEnoughSpaceForStack(FInventoryStack(1, Cell->Module)))
	{
		SetStatus(LOCTEXT("InventoryFull", "Your inventory is full."));
		return;
	}
	SetStatus(FText::GetEmpty());
	SuitPtr->RequestRemoveModule(Cell->SlotIndex);
}

void UFPAModuleScreen::OnInventoryClicked(UFPACellButton* Cell)
{
	AFPAPowerArmor* SuitPtr = Suit.Get();
	if (!SuitPtr || !Cell || !Cell->Module)
	{
		return;
	}
	if (!SuitPtr->HasFreeSlot())
	{
		SetStatus(LOCTEXT("SlotsFull", "All module slots are full. Take a module out first."));
		return;
	}
	SetStatus(FText::GetEmpty());
	SuitPtr->RequestInstallModule(Cell->Module);
}

void UFPAModuleScreen::FitToScreen()
{
	if (!HeightLimit)
	{
		return;
	}
	// The viewport in the same units as the widgets (after the game's UI scaling), less room for the panel's padding.
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const float Height = UWidgetLayoutLibrary::GetViewportSize(this).Y / Scale;
	if (Height > 1.f)
	{
		HeightLimit->SetMaxDesiredHeight(FMath::Max(Height - 100.f, 200.f));
	}
}

void UFPAModuleScreen::SetStatus(const FText& Text)
{
	if (StatusText)
	{
		StatusText->SetText(Text);
	}
}

#undef LOCTEXT_NAMESPACE
