#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "FPAPowerArmor.generated.h"

/** What the suit remembers while it sits in an inventory or a save: travels with the item, not the player. */
USTRUCT(BlueprintType)
struct FICSITPOWERARMOR_API FFPAPowerArmorItemState
{
	GENERATED_BODY()

	/** Stored energy in MJ. Negative means "never set": a freshly crafted suit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	float Energy = -1.f;
};

/**
 * FICSIT Power Armor: body slot equipment with an energy pool.
 * The server owns the energy value; clients get it by replication and only display it.
 */
UCLASS()
class FICSITPOWERARMOR_API AFPAPowerArmor : public AFGEquipment
{
	GENERATED_BODY()
public:
	AFPAPowerArmor();

	// AActor
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// AFGEquipment
	virtual void Equip(class AFGCharacterPlayer* Character) override;
	virtual void UnEquip() override;
	virtual void LoadFromItemState_Implementation(const FFGDynamicStruct& ItemState) override;
	virtual FFGDynamicStruct SaveToItemState_Implementation() const override;

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	float GetEnergy() const { return Energy; }

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	float GetMaxEnergy() const { return MaxEnergy; }

	/** Energy as 0..1, for the HUD. */
	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	float GetEnergyFraction() const { return MaxEnergy > 0.f ? Energy / MaxEnergy : 0.f; }

	/** Base energy capacity in MJ, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseMaxEnergy = 100.f;

	/** Built-in trickle charge in MJ per second, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseRechargeRate = 0.5f;

protected:
	UPROPERTY(Replicated, SaveGame)
	float Energy = 0.f;

	UPROPERTY(Replicated)
	float MaxEnergy = 100.f;

private:
	void ShowHud();
	void HideHud();

	/** Seconds since the item state was last written back, so a crash loses little. */
	float TimeSinceFlush = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<class UFPAHudWidget> HudWidget;
};
