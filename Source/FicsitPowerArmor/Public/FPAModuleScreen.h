#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "FPAModuleScreen.generated.h"

class AFPAPowerArmor;
class UFPAModuleDescriptor;

DECLARE_DELEGATE_OneParam(FFPAOnCellClicked, class UFPACellButton*);

/** A clickable cell that remembers which slot or module it stands for. */
UCLASS()
class FICSITPOWERARMOR_API UFPACellButton : public UButton
{
	GENERATED_BODY()
public:
	void Init(int32 InSlotIndex, TSubclassOf<UFPAModuleDescriptor> InModule, FFPAOnCellClicked InOnClicked);

	int32 SlotIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TSubclassOf<UFPAModuleDescriptor> Module;

	/** For a Fuel Generator fuel cell: the fuel it turns on or off. */
	UPROPERTY(Transient)
	TSubclassOf<class UFGItemDescriptor> Fuel;

private:
	UFUNCTION()
	void HandleClicked();

	FFPAOnCellClicked OnCellClicked;
};

/**
 * The suit's module screen: installed modules on top (click to take out), module items from the wearer's
 * inventory below (click to put in). Its layout is built in C++, so it needs no editor-made widget asset.
 */
UCLASS()
class FICSITPOWERARMOR_API UFPAModuleScreen : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Shows the screen and gives it the mouse and keyboard. CloseKey also closes it. */
	void Open(AFPAPowerArmor* InSuit, FKey InCloseKey);

	/** Removes the screen and hands input back to the game. */
	void Close();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildLayout();
	/** Rebuilds the slot and inventory cells when what they show has changed. */
	void Refresh(bool bForce);
	FString MakeSignature() const;
	class UWidget* MakeCell(UFPACellButton*& OutButton, TSubclassOf<UFPAModuleDescriptor> Module, int32 Count, bool bEmptySlot);

	void OnSlotClicked(UFPACellButton* Cell);
	void OnInventoryClicked(UFPACellButton* Cell);
	void OnFuelClicked(UFPACellButton* Cell);

	/** A Fuel Generator fuel: its icon, how many the wearer carries, dimmed and marked OFF when it is turned off. */
	class UWidget* MakeFuelCell(UFPACellButton*& OutButton, TSubclassOf<class UFGItemDescriptor> Fuel, int32 Count, bool bEnabled, float Efficiency);
	void SetStatus(const FText& Text);

	/** Caps the panel at the screen height; anything taller scrolls. */
	void FitToScreen();

	UFUNCTION()
	void HandleCloseClicked();

	class UFGInventoryComponent* GetWearerInventory() const;

	TWeakObjectPtr<AFPAPowerArmor> Suit;
	FKey CloseKey;
	FString LastSignature;
	bool bIsOpen = false;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> StatsText;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<class UUniformGridPanel> SlotsBox;

	UPROPERTY(Transient)
	TObjectPtr<class UUniformGridPanel> InventoryGrid;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> InventoryEmptyText;

	/** Caps the panel's height (see FitToScreen). */
	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> HeightLimit;

	/** Fuel Generator fuels (shown only while a Fuel Generator is installed). */
	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> FuelLabel;

	UPROPERTY(Transient)
	TObjectPtr<class UUniformGridPanel> FuelGrid;
};
