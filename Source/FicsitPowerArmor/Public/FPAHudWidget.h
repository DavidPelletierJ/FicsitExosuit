#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FPAHudWidget.generated.h"

/**
 * Small energy bar shown while the suit is worn. Its layout is built in C++,
 * so it needs no editor-made widget asset.
 */
UCLASS()
class FICSITPOWERARMOR_API UFPAHudWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetEnergy(float Energy, float MaxEnergy);

	/** Shows whether a power line nearby is running the Hover Thrusters. */
	void SetGridPower(bool bOnGrid);

	/** Shows how fast the wearer moves now and the top speed for the current mode, both in cm/s. */
	void SetSpeed(float Speed, float MaxSpeed);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildLayout();

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> LabelText;

	bool bShowsGridPower = false;

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> EnergyBar;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> EnergyText;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> SpeedText;
};
