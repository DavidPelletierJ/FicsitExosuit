#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "FPAPowerArmor.generated.h"

class UFPAModuleDescriptor;

/** What the suit remembers while it sits in an inventory or a save: travels with the item, not the player. */
USTRUCT(BlueprintType)
struct FICSITPOWERARMOR_API FFPAPowerArmorItemState
{
	GENERATED_BODY()

	/** Stored energy in MJ. Negative means "never set": a freshly crafted suit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	float Energy = -1.f;

	/** Installed module per slot; empty slots are null. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	TArray<TSubclassOf<UFPAModuleDescriptor>> Modules;
};

/** The suit's numbers after adding up its installed modules. */
USTRUCT(BlueprintType)
struct FICSITPOWERARMOR_API FFPASuitStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "PowerArmor")
	float MaxEnergy = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "PowerArmor")
	float RechargeRate = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "PowerArmor")
	float Drain = 0.f;
};

/**
 * FICSIT Power Armor: body slot equipment with an energy pool and module slots.
 * The server owns energy and modules; clients get them by replication and ask the server to change modules.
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
	FFPASuitStats GetStats() const;

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	const TArray<TSubclassOf<UFPAModuleDescriptor>>& GetModules() const { return Modules; }

	/** Ask the server to move one module of this type from the wearer's inventory into a free slot. */
	void RequestInstallModule(TSubclassOf<UFPAModuleDescriptor> Module);

	/** Ask the server to move the module in this slot back to the wearer's inventory. */
	void RequestRemoveModule(int32 SlotIndex);

	/**
	 * Server only. Installs module items from an inventory stack into free slots (as many as fit).
	 * Used when the wearer drags modules onto the suit's equipment slot.
	 * @return how many were installed.
	 */
	int32 InstallFromInventoryStack(class UFGInventoryComponent* Source, int32 SourceIndex);

	/** Opens or closes the module screen on this machine (wearer only). */
	void ToggleModuleScreen();

	/** Base energy capacity in MJ, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseMaxEnergy = 100.f;

	/** Built-in trickle charge in MJ per second, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseRechargeRate = 0.5f;

	/** Number of module slots. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	int32 NumModuleSlots = 4;

	/** Key that opens the module screen. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	FKey ModuleScreenKey;

protected:
	UFUNCTION(Server, Reliable)
	void Server_InstallModule(TSubclassOf<UFPAModuleDescriptor> Module);

	UFUNCTION(Server, Reliable)
	void Server_RemoveModule(int32 SlotIndex);

	UPROPERTY(Replicated, SaveGame)
	float Energy = 0.f;

	UPROPERTY(Replicated, SaveGame)
	TArray<TSubclassOf<UFPAModuleDescriptor>> Modules;

private:
	/** Makes Modules exactly NumModuleSlots long. */
	void NormalizeSlots();

	class APlayerController* GetLocalWearerController() const;
	void UpdateLocalUi();
	void HideAllUi();

	/** Seconds since the item state was last written back, so a crash loses little. */
	float TimeSinceFlush = 0.f;

	bool bModuleKeyWasDown = false;

	UPROPERTY(Transient)
	TObjectPtr<class UFPAHudWidget> HudWidget;

	UPROPERTY(Transient)
	TObjectPtr<class UFPAModuleScreen> ModuleScreen;
};
