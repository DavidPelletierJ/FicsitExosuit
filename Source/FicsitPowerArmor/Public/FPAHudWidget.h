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

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildLayout();

	UPROPERTY(Transient)
	TObjectPtr<class UProgressBar> EnergyBar;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> EnergyText;
};
