#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "FPAResearch.h"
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

	/** Energy left from the fuel item the Fuel Generator last burned, in MJ. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	float FuelBuffer = 0.f;

	/** False until the wearer picks fuels in the module screen; until then the default fuels burn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	bool bFuelChoiceMade = false;

	/** The fuels the wearer turned on for the Fuel Generator (only used once bFuelChoiceMade is set). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "ItemState|PowerArmor")
	TArray<TSubclassOf<class UFGItemDescriptor>> EnabledFuels;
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

	float GeneratorRate = 0.f;
	/** cm/s added to the top sprint and walking speed. */
	float SprintSpeedAdd = 0.f;
	float WalkSpeedAdd = 0.f;
	float DrainWhileSprinting = 0.f;
	/** Extra jump height as a share of the normal jump. */
	float JumpHeightBonus = 0.f;
	float EnergyPerJump = 0.f;
	/** Jetpack Thrusters: extra thrust (share of normal), fuel use (multiplier) and refill speed (multiplier). */
	float JetpackThrustBonus = 0.f;
	float JetpackFuelFactor = 1.f;
	float JetpackRefillFactor = 1.f;
	float DrainWhileThrusting = 0.f;
	/** Hover Thrusters: top flying speed while sprinting (cm/s; 0 = can't fly) and MJ per second while flying. */
	float FlightSpeed = 0.f;
	float DrainWhileFlying = 0.f;
	/** Boost Jets: dash speed (cm/s; 0 = no dash) and MJ per dash. */
	float BoostSpeed = 0.f;
	float EnergyPerBoost = 0.f;
	bool bPreventsFallDamage = false;
	float EnergyPerFallMeter = 0.f;
	float DamageReduction = 0.f;
	bool bBlocksGas = false;
	/** MJ per second while blocking gas in light exposure (more in heavy exposure). */
	float GasDrain = 0.f;
	bool bBlocksRadiation = false;
	/** MJ per second while blocking radiation in light exposure (more in heavy exposure). */
	float RadiationDrain = 0.f;
	/** 0 = no shield. */
	float ShieldEnergyPerDamage = 0.f;
	float RepairRate = 0.f;
	float EnergyPerHealthRepaired = 0.f;
	/** Share of a fuel item's energy the Fuel Generator keeps. */
	float GeneratorEfficiency = 0.f;
	/** Module slots, with research. */
	int32 NumSlots = 0;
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
	virtual float AdjustDamage_Implementation(const float DamageAmount, const class UDamageType* DamageType,
		class AController* InstigatedBy, AActor* DamageCauser) override;

	/** True while the suit has energy, so modules that need power work. */
	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	bool IsPowered() const { return Energy > 0.01f; }

	/** The fuel the Fuel Generator is burning now, or null. */
	TSubclassOf<class UFGItemDescriptor> GetBurningFuel() const { return BurningFuel; }

	/** Whether the Fuel Generator may burn this fuel (the wearer's pick, or the default fuels if they never picked). */
	bool IsFuelEnabled(TSubclassOf<class UFGItemDescriptor> Fuel) const;

	/** Ask the server to let the Fuel Generator burn this fuel, or stop burning it. */
	void RequestSetFuelEnabled(TSubclassOf<class UFGItemDescriptor> Fuel, bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	float GetEnergy() const { return Energy; }

	/** True while Hover Thrusters are installed and a powered power line is close enough to run them. */
	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	bool IsOnGridPower() const { return bOnGridPower; }

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	FFPASuitStats GetStats() const;

	UFUNCTION(BlueprintPure, Category = "PowerArmor")
	const TArray<TSubclassOf<UFPAModuleDescriptor>>& GetModules() const { return Modules; }

	/** Module slots, base plus research. */
	int32 GetNumSlots() const;

	/** True if a module can be installed now. */
	bool HasFreeSlot() const;

	/** MAM research done in this world (looked up at most once a second). */
	const FFPAResearchEffect& GetResearch() const;

	/** Ask the server to move one module of this type from the wearer's inventory into a free slot. */
	void RequestInstallModule(TSubclassOf<UFPAModuleDescriptor> Module);

	/** Ask the server to move the module in this slot back to the wearer's inventory. */
	void RequestRemoveModule(int32 SlotIndex);

	/** Hooks the game's player customization so the suit tint survives the game re-applying the wearer's colors. */
	static void InstallTintHook();

	/** Hooks the Jetpack's thrust and fuel math, so the Jetpack Thrusters module boosts the wearer's own Jetpack. */
	static void InstallJetpackHooks();

	/** The worn, powered suit's Jetpack Thrusters numbers, or false if this jetpack gets no boost. */
	static bool GetJetpackBoost(const class AFGJetPack* Jetpack, FFPASuitStats& OutStats);

	/** Seconds without thrust before the Jetpack starts refilling in mid-air. */
	static constexpr float JetpackAirRefillDelay = 0.3f;

	/** Server: how long the wearer's Jetpack has been idle. */
	float JetpackIdleSeconds = 0.f;

	/**
	 * Server only. Installs module items from an inventory stack into free slots (as many as fit).
	 * Used when the wearer drags modules onto the suit's equipment slot.
	 * @return how many were installed.
	 */
	int32 InstallFromInventoryStack(class UFGInventoryComponent* Source, int32 SourceIndex);

	/**
	 * Extra top speed (cm/s) the suit gives this movement component right now: added by the GetMaxSpeed hook on top
	 * of whatever the game and other mods work out. 0 when nobody wearing a powered suit owns it.
	 */
	static float GetMaxSpeedBonus(const class UFGCharacterMovementComponent* Movement, float GameSpeed);

	/** The worn Blade Runners' speed factor (1 without them): it multiplies the suit's speed bonus too. */
	static float GetBladeRunnersFactor(const class UFGCharacterMovementComponent* Movement);

	/** Whether a powered suit is adding speed to this movement component right now (cheap check for the hook). */
	static bool HasSpeedBonus(const class UFGCharacterMovementComponent* Movement) { return SpeedBonuses.Contains(Movement); }

	/**
	 * Boost Jets in flight: moves the wearer along the dash for this physics step, in place of the game's own flying or
	 * Hoverpack movement (flying stops dead every frame no movement key is held, which would cancel the dash).
	 * @return true if it did, so the game's step must be skipped.
	 */
	static bool TickFlightDash(class UFGCharacterMovementComponent* Movement, float DeltaSeconds);

	/** Whether the game's flight or Hoverpack is carrying this movement component. */
	static bool IsInFlight(const class UFGCharacterMovementComponent* Movement);

	/** Jetpack Thrusters: the air-control multiplier for this movement component right now (1 unless its Jetpack is thrusting). */
	static float GetJetpackAirFactor(const class UFGCharacterMovementComponent* Movement);

	/** Opens or closes the module screen on this machine (wearer only). */
	void ToggleModuleScreen();

	/** Base energy capacity in MJ, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseMaxEnergy = 100.f;

	/** Built-in trickle charge in MJ per second, before modules. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	float BaseRechargeRate = 0.75f;

	/** Number of module slots. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	int32 NumModuleSlots = 4;

	/** Key that opens the module screen. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	FKey ModuleScreenKey;

	/** Key that switches between first and third person while the suit is worn. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	FKey ThirdPersonKey;

	/** Key that fires the Boost Jets. */
	UPROPERTY(EditDefaultsOnly, Category = "PowerArmor")
	FKey BoostKey;

	/** The energy difficulty this suit runs at (FFPASettings): the host's. */
	int32 GetEnergyLevel() const { return EnergyLevel; }

	/** The keys bound to the suit's actions. Invalid where the player cleared the binding. */
	static void FindBoundKeys(class APlayerController* PC, FKey& OutModule, FKey& OutView, FKey& OutBoost);

protected:
	/** The wearer's own speed setting (FFPASettings). */
	UFUNCTION(Server, Reliable)
	void Server_SetSpeedLevel(int32 Level);

	UFUNCTION(Server, Reliable)
	void Server_InstallModule(TSubclassOf<UFPAModuleDescriptor> Module);

	UFUNCTION(Server, Reliable)
	void Server_RemoveModule(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void Server_SetFuelEnabled(TSubclassOf<class UFGItemDescriptor> Fuel, bool bEnabled);

	/** Boost Jets: the wearer pressed the boost key, looking this way. */
	UFUNCTION(Server, Reliable)
	void Server_Boost(FVector_NetQuantizeNormal Direction);

	/** See FFPAPowerArmorItemState: the Fuel Generator's fuel choice. */
	UPROPERTY(Replicated)
	bool bFuelChoiceMade = false;

	UPROPERTY(Replicated)
	TArray<TSubclassOf<class UFGItemDescriptor>> EnabledFuels;

	UPROPERTY(Replicated, SaveGame)
	float Energy = 0.f;

	UPROPERTY(Replicated, SaveGame)
	TArray<TSubclassOf<UFPAModuleDescriptor>> Modules;

	/** Fuel item currently feeding the generator (for the module screen). */
	UPROPERTY(Replicated)
	TSubclassOf<class UFGItemDescriptor> BurningFuel;

	UPROPERTY(SaveGame)
	float FuelBuffer = 0.f;

private:
	/** Takes over changes to the mod's settings. */
	void UpdateSettings();

	/** See FFPASettings. The energy level is the host's; the speed level is the wearer's, known to them and the server. */
	UPROPERTY(Replicated)
	int32 EnergyLevel = 1;
	int32 SpeedLevel = 1;

	/** Makes Modules as long as the slot count (keeping any installed module past the end). */
	void NormalizeSlots();

	/** First empty slot within the slot count, or INDEX_NONE. */
	int32 FindFreeSlot() const;

	/**
	 * Tints the wearer's pioneer suit red (purple once the Mk.2 milestone is bought, gold with Mk.3) while worn, by
	 * re-applying their customization with other colors. Their saved colors are never changed; taking the suit off
	 * applies them again.
	 */
	void UpdateSuitTint(bool bWorn);

	/** Tint now on the wearer (0 none, 1 red, 2 purple, 3 gold), set back to 0 when the game re-applies their own colors. */
	uint8 AppliedTint = 0;
	TWeakObjectPtr<class AFGCharacterPlayer> TintedCharacter;

	mutable FFPAResearchEffect CachedResearch;
	mutable double ResearchCacheTime = -1.0;

	/** Server: highest point (Z) of the wearer's current or last fall, and whether they were falling last tick. */
	float FallApexZ = 0.f;
	bool bWasFalling = false;

	/** Last research summary written to the log, so a change shows up once. */
	mutable FString LoggedResearch;

	/** Last online state written to the log. */
	bool bLoggedOnline = false;

	/** Server: energy in and out for this frame. */
	void TickEnergy(float DeltaSeconds, const FFPASuitStats& Stats);

	/** Server: turns fuel from the wearer's inventory into energy. Returns MJ added. */
	float RunGenerator(float DeltaSeconds, float Rate, float Efficiency, float Room);

	/**
	 * Server and wearer's client: adds our sprint and jump bonuses to the movement component as deltas, so
	 * other things changing the same values (like Blade Runners) keep working. Pass bActive = false to take them off.
	 */
	void ApplyMovementBonuses(bool bActive, const FFPASuitStats& Stats);

	class UFGCharacterMovementComponent* GetWearerMovement() const;

	/** Walk and sprint top-speed additions per movement component, read by the GetMaxSpeed hook. */
	struct FSpeedAdd
	{
		float Sprint = 0.f;
		float Walk = 0.f;
		/** Jetpack Thrusters: sideways speed and air control while the Jetpack thrusts are multiplied by this. */
		float JetpackFactor = 1.f;
		/** Hover Thrusters: top flying speed while sprinting (0 = the suit isn't flying them, leave the game's speed). */
		float FlySpeed = 0.f;
	};
	static TMap<const class UFGCharacterMovementComponent*, FSpeedAdd> SpeedBonuses;

	/** Boost Jets: a dash in flight (Hover Thrusters or the game's Hoverpack), run by TickFlightDash. */
	struct FFlightDash
	{
		FVector Direction = FVector::ZeroVector;
		/** Speed along Direction before the dash, kept after it, and what the dash adds on top. */
		float CarrySpeed = 0.f;
		float AddedSpeed = 0.f;
		float StartTime = 0.f;
	};
	static TMap<const class UFGCharacterMovementComponent*, FFlightDash> FlightDashes;

	/** Server and wearer's client: lets the wearer toggle the game's own flight (double-tap Jump) while Hover Thrusters
	 *  are installed and powered, and ends a flight when they can't keep it up. */
	void UpdateFlight(const FFPASuitStats& Stats);

	/** Takes flight away from the last wearer (suit taken off): lands them in a fall and restores the game's setting. */
	void ReleaseFlight();

	/** Ends the wearer's flight: they fall from where they are. */
	static void StopFlight(class AFGCharacterPlayer* Wearer);

	/** Whether the player has the game's own Flying Mode (Advanced Game Settings): then the suit leaves flight alone. */
	static bool HasGameFlightMode(const class AFGCharacterPlayer* Wearer);

	/** The character we last let fly. */
	TWeakObjectPtr<class AFGCharacterPlayer> FlightWearer;

	/** Flight needs more than the reserve (see FFPAContent::FlightReserve); false once it ran down, until it charges back. */
	bool bFlightPowered = true;

	/** Server: works out bOnGridPower (see FFPAContent::GridRange). */
	void UpdateGridPower(const FFPASuitStats& Stats);

	/** Hover Thrusters are drawing from a power line nearby: flying costs no suit energy, even with an empty cell. */
	UPROPERTY(Replicated)
	bool bOnGridPower = false;

	/** Server: the line we draw from, and the last search that found none: where and when it ran, and how far the wearer
	 *  can move from there before any line could be in range. */
	TWeakObjectPtr<class AFGBuildableWire> GridWire;
	FVector GridSearchLocation = FVector::ZeroVector;
	float GridSearchClearance = 0.f;
	float GridSearchTime = -1000.f;

	/** Wearer's machine: the boost key was pressed. Fires the Boost Jets if they can. */
	void TryBoost();

	/** Server and wearer's client: the dash itself. */
	void ApplyBoost(const FVector& Direction, float Speed);

	/** World time of the last dash asked for on this machine, and the last one the server paid for. */
	float LastBoostTime = -1000.f;
	float ServerLastBoostTime = -1000.f;

	/**
	 * Server: for a moment after a joined player's dash, their own machine decides where they are. It ran the dash as
	 * soon as the key went down, the server only once the request arrived, so the two would disagree and the server
	 * would snap the player back.
	 */
	void TrustWearerMoves(float Seconds);

	/** Server: hands movement back to the server once the time is up (or now, if bNow). */
	void UpdateWearerMoveTrust(bool bNow);

	/** Server: when trusting the wearer's moves ends, the movement component it was set on, and what it had before. */
	float TrustMovesUntil = -1.f;
	TWeakObjectPtr<class UFGCharacterMovementComponent> TrustedMovement;
	bool bTrustPrevIgnoreErrors = false;
	bool bTrustPrevAcceptPosition = false;

	/** Movement bonuses currently added, and the component they were added to. */
	TWeakObjectPtr<class UFGCharacterMovementComponent> BonusTarget;
	float AppliedJumpDelta = 0.f;

	/** Last jump time seen on the movement component, to charge Jump Boosters once per jump. */
	float LastSeenJumpTime = -1.f;

	/** Server: takes up to Damage points off using suit energy at CostPerPoint MJ each. Returns what is left. */
	float AbsorbWithEnergy(float Damage, float CostPerPoint, float& OutAbsorbed);

	/** Server: Auto-Repair healing for this frame. */
	void TickRepair(float DeltaSeconds, const FFPASuitStats& Stats);

	/** Server: world time the wearer last lost health, for the Auto-Repair delay. */
	float LastDamageTime = -1000.f;

	/** Server: healing earned but not yet applied (applied in whole points, so the heal isn't sent every frame). */
	float PendingRepair = 0.f;

	/** Server: what the protection modules did since the last log line. */
	float ReportArmor = 0.f, ReportGas = 0.f, ReportRadiation = 0.f, ReportShield = 0.f, ReportRepair = 0.f;
	float TimeSinceReport = 0.f;

	/** Server: gas and radiation blocked lately (decays over ExposureTime seconds), and when each last hit. */
	float GasExposure = 0.f;
	float RadiationExposure = 0.f;
	float LastGasTime = -1000.f;
	float LastRadiationTime = -1000.f;

	/** Whether powered module effects are on (see the hysteresis in Tick). */
	bool bModulesOnline = true;

	class APlayerController* GetLocalWearerController() const;
	void UpdateLocalUi();
	void HideAllUi();

	/** Seconds since the item state was last written back, so a crash loses little. */
	float TimeSinceFlush = 0.f;

	bool bModuleKeyWasDown = false;
	bool bViewKeyWasDown = false;
	bool bBoostKeyWasDown = false;

	/** Keys bound in Options > Controls > Keybinds (FICSIT Exosuit section), looked up once a second. Fall back to
	 * ModuleScreenKey / ThirdPersonKey / BoostKey if the game doesn't know our key assets. */
	void RefreshBoundKeys(class APlayerController* PC);
	FKey BoundModuleKey;
	FKey BoundViewKey;
	FKey BoundBoostKey;
	double KeysCheckedTime = -1.0;

	/** Wearer's machine: switches the wearer between first and third person (the game's own camera modes). */
	void ToggleThirdPerson();

	/** Puts the wearer back in first person if the suit put them in third (taking the suit off). */
	void LeaveThirdPerson();

	/** The suit switched the wearer to third person on this machine. */
	bool bThirdPersonBySuit = false;

	UPROPERTY(Transient)
	TObjectPtr<class UFPAHudWidget> HudWidget;

	UPROPERTY(Transient)
	TObjectPtr<class UFPAModuleScreen> ModuleScreen;
};
