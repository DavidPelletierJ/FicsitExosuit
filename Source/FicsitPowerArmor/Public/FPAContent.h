#pragma once

#include "CoreMinimal.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "FPAContent.generated.h"

/** The Power Armor item. */
UCLASS()
class FICSITPOWERARMOR_API UFPADesc_PowerArmor : public UFGEquipmentDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_PowerArmor();
	void SetIcons(class UTexture2D* Small, class UTexture2D* Big);

	/** Rewrites the suit's description: its keys and the mod's settings (FFPASettings), then its upgrade numbers (Module Racks, Power Management). */
	void SetUpgradeText(const FText& Upgrades);
};

/**
 * Base for every item that can be installed in the suit's module slots.
 * Each subclass sets its stats in its constructor; the suit adds up the stats of everything installed.
 */
UCLASS(Abstract)
class FICSITPOWERARMOR_API UFPAModuleDescriptor : public UFGItemDescriptor
{
	GENERATED_BODY()
public:
	UFPAModuleDescriptor();
	void SetIcons(class UTexture2D* Small, class UTexture2D* Big);

	/** Extra energy capacity in MJ. */
	UPROPERTY(EditDefaultsOnly, Category = "Module")
	float CapacityBonus = 0.f;

	/** Extra recharge in MJ per second. */
	UPROPERTY(EditDefaultsOnly, Category = "Module")
	float RechargeBonus = 0.f;

	/** Energy used all the time while installed, in MJ per second. */
	UPROPERTY(EditDefaultsOnly, Category = "Module")
	float PassiveDrain = 0.f;

	/** Fuel generator: MJ per second it can feed into the suit, burning fuel items from the wearer's inventory. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Power")
	float GeneratorRate = 0.f;

	/** Added to the top sprint speed, in cm/s. Movement modules don't stack: the best one installed counts. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float SprintSpeedAdd = 0.f;

	/** Added to the top walking speed, in cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float WalkSpeedAdd = 0.f;

	/** MJ per second while sprinting. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float DrainWhileSprinting = 0.f;

	/** Extra jump height as a share of the normal jump (1 = twice as high). */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float JumpHeightBonus = 0.f;

	/** MJ per jump. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float EnergyPerJump = 0.f;

	/** Extra jetpack thrust (and top climb speed) as a share of normal: 0.5 = 50% more. Needs a Jetpack in the Back slot. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float JetpackThrustBonus = 0.f;

	/** MJ per second while the jetpack is thrusting. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float DrainWhileThrusting = 0.f;

	/** Cancels fall damage. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	bool bPreventsFallDamage = false;

	/** MJ per meter fallen, paid on a landing that would hurt. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float EnergyPerFallMeter = 0.f;

	/** Share of damage from attacks and other hits taken off, without using energy (0.2 = 20%). Stacks up to a cap. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	float DamageReduction = 0.f;

	/** Blocks poison gas damage, the way the Gas Mask does. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	bool bBlocksGas = false;

	/** Blocks radiation damage. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	bool bBlocksRadiation = false;

	/** MJ per second while blocking gas or radiation in light exposure; heavy exposure costs up to 1.5x this. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	float HazardDrain = 0.f;

	/** Energy shield: MJ per point of damage absorbed (0 = not a shield). */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	float ShieldEnergyPerDamage = 0.f;

	/** Lets the wearer fly (the game's own flight: double-tap Jump). Top flying speed while sprinting, in cm/s; half that otherwise. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Flight")
	float FlightSpeed = 0.f;

	/** MJ per second while flying. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Flight")
	float DrainWhileFlying = 0.f;

	/** Boost Jets: speed of the dash in the air, in cm/s (0 = no boost). */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Flight")
	float BoostSpeed = 0.f;

	/** MJ per dash. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Flight")
	float EnergyPerBoost = 0.f;

	/** Health restored per second once the wearer has gone a few seconds without taking damage. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	float RepairRate = 0.f;

	/** MJ per point of health restored. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Protection")
	float EnergyPerHealthRepaired = 0.f;

	/** One line per stat, e.g. "+100 MJ capacity". */
	static FText GetStatsText(TSubclassOf<UFPAModuleDescriptor> Module);
	/** With Research: the numbers at the Mk that research has reached (module screen). Without: the plain Mk.1 numbers. */
	static FText GetStatsTextFor(const UFPAModuleDescriptor* Module, const struct FFPAResearchEffect* Research = nullptr, bool bUpgradeNote = true);

	/** Rebuilds the description with the module's numbers at every Mk (from the research table) in place of the general upgrade note. */
	void SetUpgradeText(const FText& Upgrades);

	/** The Mk (1-5) this module has reached with MAM research. */
	static int32 GetMkLevel(const UFPAModuleDescriptor* Module, const struct FFPAResearchEffect& Research);

protected:
	/** Sets name and description; the description gets the stat lines appended. Call at the end of a subclass constructor. */
	void SetNameAndDescription(const FText& Name, const FText& InFlavor);

	/** The flavor text, kept to rebuild the description. */
	FText Flavor;
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_BatteryCell : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_BatteryCell();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_Capacitor : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_Capacitor();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_FuelGenerator : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_FuelGenerator();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_SprintServos : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_SprintServos();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_JumpBoosters : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_JumpBoosters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_JetpackThrusters : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_JetpackThrusters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_HoverThrusters : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_HoverThrusters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_BoostJets : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_BoostJets();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_FallDampeners : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_FallDampeners();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_ArmorPlating : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_ArmorPlating();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_GasFilter : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_GasFilter();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_RadiationShielding : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_RadiationShielding();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_EnergyShield : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_EnergyShield();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_AutoRepair : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_AutoRepair();
};

/** Base for the mod's Equipment Workshop recipes. Subclasses set the product; ingredients are filled in at startup. */
UCLASS(Abstract)
class FICSITPOWERARMOR_API UFPARecipeBase : public UFGRecipe
{
	GENERATED_BODY()
public:
	UFPARecipeBase();
	void SetIngredients(const TArray<FItemAmount>& Ingredients);
protected:
	void SetProduct(TSubclassOf<UFGItemDescriptor> Item, int32 Amount = 1);
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_PowerArmor : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_PowerArmor();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_BatteryCell : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_BatteryCell();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_Capacitor : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_Capacitor();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_FuelGenerator : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_FuelGenerator();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_SprintServos : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_SprintServos();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_JumpBoosters : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_JumpBoosters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_JetpackThrusters : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_JetpackThrusters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_HoverThrusters : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_HoverThrusters();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_BoostJets : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_BoostJets();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_FallDampeners : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_FallDampeners();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_ArmorPlating : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_ArmorPlating();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_GasFilter : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_GasFilter();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_RadiationShielding : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_RadiationShielding();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_EnergyShield : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_EnergyShield();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_AutoRepair : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_AutoRepair();
};

/** HUB milestone that unlocks the Power Armor and its first modules. */
UCLASS()
class FICSITPOWERARMOR_API UFPASchematic_PowerArmor : public UFGSchematic
{
	GENERATED_BODY()
public:
	UFPASchematic_PowerArmor();
	void SetCostAndIcon(const TArray<FItemAmount>& Cost, class UTexture2D* Icon);
	void SetCost(const TArray<FItemAmount>& Cost) { mCost = Cost; }
	void SetUnlocks(const TArray<class UFGUnlock*>& Unlocks);
	void SetDependencies(const TArray<class UFGAvailabilityDependency*>& Dependencies);
};

/** Tier 5 HUB milestone: opens the rest of the suit's frame, enough slots for one of every module. */
UCLASS()
class FICSITPOWERARMOR_API UFPASchematic_PowerArmorMk2 : public UFPASchematic_PowerArmor
{
	GENERATED_BODY()
public:
	UFPASchematic_PowerArmorMk2();
};

/** Tier 7 HUB milestone: flight. Unlocks the Hover Thrusters and Boost Jets Modules and the FICSIT Flight MAM tree, and more slots. */
UCLASS()
class FICSITPOWERARMOR_API UFPASchematic_PowerArmorMk3 : public UFPASchematic_PowerArmor
{
	GENERATED_BODY()
public:
	UFPASchematic_PowerArmorMk3();
};

/**
 * Fills in the parts of the content defaults that point at base-game assets (icons, ingredients, unlocks).
 * Done at game instance INITIALIZATION instead of in constructors, so no game asset loads during module startup.
 */
struct FFPAContent
{
	static void InitializeDefaults();

	/**
	 * Server: gives the recipes of the modules that wait for later game content (Gas Filter, Radiation Shielding,
	 * Auto-Repair, Jetpack Thrusters) once the Power Armor recipe and what each one needs are both available. Called
	 * whenever recipes are added and after a save loads (see FFPAHooks). bAnnounce posts a chat line per module.
	 */
	static void UnlockLateModules(class AFGRecipeManager* Recipes, bool bAnnounce);

	/** Every item the Fuel Generator module can burn, least energy first (the order it uses them up). Filled in by InitializeDefaults. */
	static const TArray<TSubclassOf<UFGItemDescriptor>>& GetGeneratorFuels();

	/** The fuels a suit burns until its wearer picks their own. */
	static const TArray<TSubclassOf<UFGItemDescriptor>>& GetDefaultGeneratorFuels();

	/** Upgrade lines are named by their FFPAIcons key, except walking speed (Stride Assist), which shares the Sprint Servos icon. */
	static constexpr const TCHAR* WalkLine = TEXT("Walk");

	/** The recipe card a research line shows in the MAM (its module, or the suit). */
	static TSubclassOf<UFGRecipe> GetLineRecipe(const TCHAR* Line);

	/** What a research changes, e.g. "Top walking speed: 15 m/s → 20 m/s", one line per number. */
	static FText GetUpgradeSummary(const TCHAR* Line, const struct FFPAResearchEffect& Before, const struct FFPAResearchEffect& After);

	/** Writes every module's (and the suit's) numbers at each Mk into its description. Called at startup after the research setup, and when the settings or keys they mention change. */
	static void RefreshDescriptions();

	/** Damage types the Gas Filter blocks (the Gas Mask's list). Filled in by InitializeDefaults. */
	static const TArray<TSubclassOf<UDamageType>>& GetGasDamageTypes();

	/** The damage type radiation deals, or null. Filled in by InitializeDefaults. */
	static TSubclassOf<UDamageType> GetRadiationDamageType();

	/** Share of a fuel item's energy value the Fuel Generator turns into suit energy. */
	static constexpr float GeneratorEfficiency = 0.25f;

	/** The pioneer's normal top speeds in cm/s, for module descriptions. */
	static constexpr float BaseSprintSpeed = 900.f;
	static constexpr float BaseWalkSpeed = 500.f;

	/** Most damage Armor Plating can take off, however many plates are installed. */
	static constexpr float MaxDamageReduction = 0.6f;
	/** Gas and radiation drain: light exposure costs the module's HazardDrain, heavy exposure (this many damage per
	 *  second or more) costs HeavyExposureFactor times that, in between it scales. */
	static constexpr float HeavyExposureFactor = 1.5f;
	static constexpr float HeavyExposureDamageRate = 10.f;

	/** Seconds without taking damage before Auto-Repair starts healing. */
	static constexpr float RepairDelay = 5.f;

	/** Auto-Repair stops below this share of the suit's capacity, keeping energy for the modules that protect you. */
	static constexpr float RepairReserve = 0.25f;

	/** Module slots the Tier 5 milestone adds (4 base + 8 = one of each of the 12 modules). */
	static constexpr int32 Mk2ExtraSlots = 8;

	/** Module slots the Tier 7 milestone adds: with the 4 Module Racks, a second full row of 12 on the module screen. */
	static constexpr int32 Mk3ExtraSlots = 8;

	/** Flying speed without sprinting, as a share of the Hover Thrusters' top (sprinting) flying speed. */
	static constexpr float FlightCruiseShare = 0.6f;

	/** Flight cuts out at this share of the suit's capacity (at least FlightReserveMin MJ), so the Fall Dampeners can
	 *  still pay for the landing. It comes back once FlightRestart MJ more has charged. */
	static constexpr float FlightReserve = 0.1f;
	static constexpr float FlightReserveMin = 10.f;
	static constexpr float FlightRestart = 5.f;

	/** Hover Thrusters run on the grid instead of the suit's cell within this distance of a powered power line [cm].
	 *  Once connected they hold on a little further out, so the edge doesn't flicker. */
	static constexpr float GridRange = 3000.f;
	static constexpr float GridRangeHold = 3300.f;

	/** Boost Jets: seconds between dashes, and how long a dash in flight holds its speed, then takes to slow back down. */
	static constexpr float BoostCooldown = 1.5f;
	static constexpr float BoostHoldTime = 0.35f;
	static constexpr float BoostEaseTime = 0.3f;
};
