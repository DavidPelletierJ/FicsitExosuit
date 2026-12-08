#pragma once

#include "CoreMinimal.h"
#include "FGSchematic.h"
#include "FGResearchTree.h"
#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "FPAResearch.generated.h"

/** Met once all the given schematics are purchased. (The game's class is abstract and its setter editor-only.) */
UCLASS()
class FICSITPOWERARMOR_API UFPASchematicPurchasedDependency : public UFGSchematicPurchasedDependency
{
	GENERATED_BODY()
public:
	void SetSchematics(const TArray<TSubclassOf<UFGSchematic>>& Schematics);
};

/**
 * What a Power Armor research does to the suit. The suit adds up the effects of every research purchased in the
 * world. Module upgrades follow one pattern: the module is Mk.1, and each Mk.2-5 research adds the module's own
 * amount again (2x, 3x, 4x, 5x), or makes it that many times as energy-efficient. They only work with the module installed.
 */
struct FICSITPOWERARMOR_API FFPAResearchEffect
{
	// Suit power
	float BaseCapacity = 0.f;          // MJ added to the suit's own cell
	float BaseRecharge = 0.f;          // MJ/s added to the suit's own charger
	float EnergyCostReduction = 0.f;   // share off every module's energy use
	// Power modules
	float BatteryBoost = 0.f;          // extra share of Battery Cell capacity
	float CapacitorBoost = 0.f;        // extra share of Capacitor recharge
	float GeneratorRateBoost = 0.f;    // extra share of Fuel Generator rate
	float GeneratorEfficiency = 0.f;   // added to the share of fuel energy the generator keeps
	// Movement modules
	float SprintSpeed = 0.f;           // cm/s added to Sprint Servos' sprint
	float WalkSpeed = 0.f;             // cm/s added to Sprint Servos' walk
	float JumpHeight = 0.f;            // added to Jump Boosters' extra height (share of a normal jump)
	float FallEfficiency = 0.f;        // Fall Dampeners' energy per landing is divided by 1 + this
	// Jetpack Thrusters module
	float JetpackThrust = 0.f;         // added to the extra thrust (share of normal)
	float JetpackFuelEfficiency = 0.f; // jetpack fuel use is divided by 1 + this
	float JetpackRefill = 0.f;         // jetpack tank refills 1 + this times as fast
	// Flight modules (FICSIT Flight tree)
	float HoverSpeed = 0.f;            // cm/s added to Hover Thrusters' top flying speed
	float HoverEfficiency = 0.f;       // Hover Thrusters' energy use while flying is divided by 1 + this
	float BoostSpeed = 0.f;            // cm/s added to the Boost Jets' dash speed
	// Protection modules
	float ArmorPerPlate = 0.f;         // added to each Armor Plating's damage reduction
	float ArmorCap = 0.f;              // added to the plating cap
	float GasEfficiency = 0.f;         // Gas Filter energy use is divided by 1 + this
	float RadiationEfficiency = 0.f;   // Radiation Shielding energy use is divided by 1 + this
	float ShieldEfficiency = 0.f;      // Energy Shield energy use is divided by 1 + this
	float RepairRateBoost = 0.f;       // extra share of Auto-Repair healing
	// Slots
	int32 ExtraSlots = 0;
	/** The Tier 5 "FICSIT Exosuit Mk.2" milestone is purchased (the suit turns purple). Not summed by Add. */
	bool bSuitMk2 = false;
	/** The Tier 7 "FICSIT Exosuit Mk.3" milestone is purchased (flight; the suit turns gold). Not summed by Add. */
	bool bSuitMk3 = false;

	void Add(const FFPAResearchEffect& Other);

	/** One line per effect, for research descriptions. */
	FText Describe() const;

	/** Everything researched so far in this world. */
	static FFPAResearchEffect GetPurchased(const UObject* WorldContext);
};

/** Which of the Power Armor's MAM trees a research sits in. */
enum class EFPAResearchTree : uint8
{
	Power,
	Movement,
	Protection,
	Hazard,
	Jetpack,
	Flight,
};

/**
 * MAM research for the Power Armor. Every research's numbers, place in the tree, cost and icon come from one table in
 * FPAResearch.cpp, looked up by class name; the subclasses below only exist so each research is its own schematic.
 */
UCLASS(Abstract)
class FICSITPOWERARMOR_API UFPAResearchSchematic : public UFGSchematic
{
	GENERATED_BODY()
public:
	UFPAResearchSchematic();

	FFPAResearchEffect Effect;

	/** The MAM tree this research is shown in. */
	EFPAResearchTree Tree = EFPAResearchTree::Power;

	/** Where the node sits in the MAM tree (column, row; odd columns sit half a row higher), and the research that must be done first. */
	FIntPoint TreeCoordinates = FIntPoint::ZeroValue;
	TArray<TSubclassOf<UFPAResearchSchematic>> Parents;

	/** Fills in cost, icon, the reward cards and the dependency on the parent from the table. Called at startup. */
	void Setup(UClass* InfoUnlockClass);

	void SetCost(const TArray<FItemAmount>& Cost) { mCost = Cost; }

	/** Writes what this research changes into its description and reward card, with the mod's settings included. */
	void RefreshText();

	/** Each research step of one upgrade line (FFPAContent line key), Mk.2 first. */
	static TArray<FFPAResearchEffect> GetLineSteps(const TCHAR* LineKey);

	/** All the Power Armor research, in table order. */
	static const TArray<TSubclassOf<UFPAResearchSchematic>>& GetAll();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_PowerCell1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Charger1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_PowerCell2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Charger2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Efficiency1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Efficiency2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_DenseCells : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_CapacitorCoils : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_GeneratorTuning : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Sprint1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Sprint2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Sprint3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Stride1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Stride2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Stride3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Jump1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Jump2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Jump3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_ShockAbsorbers : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Plating : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_FilterEfficiency : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_ShieldEmitters : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_NanoRepair : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Expansion1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Expansion2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Expansion3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_PowerCell3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Charger3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Efficiency3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Battery3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Battery4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Capacitor3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Capacitor4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Generator3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Generator4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Fall3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Fall4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Armor3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Armor4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Shield3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Shield4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Gas3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Gas4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Radiation2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Radiation3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Radiation4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Repair3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Repair4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_PowerCell4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Charger4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Battery5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Capacitor5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Generator5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Efficiency4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Expansion4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Stride4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Jump4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Sprint4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Fall5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Shield5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Armor5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Repair5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Gas5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Radiation5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

// FICSIT Jetpack tree: thrust, fuel efficiency and refill speed for the Jetpack Thrusters module.
UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetThrust2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetThrust3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetThrust4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetThrust5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetFuel2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetFuel3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetFuel4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetFuel5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetRefill2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetRefill3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetRefill4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_JetRefill5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

// FICSIT Flight tree: flying speed and energy use for Hover Thrusters, dash speed for Boost Jets.
UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverSpeed2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverSpeed3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverSpeed4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverSpeed5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverEff2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverEff3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverEff4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_HoverEff5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Boost2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Boost3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Boost4 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Boost5 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

/**
 * One of the Power Armor's trees in the MAM (Power, Movement, Protection, Hazard Shielding, Jetpack, Flight). All but
 * Flight open with the Power Armor milestone, Flight with the Mk.3 one; their nodes are built at startup from the
 * research table (see BuildNodes).
 */
UCLASS(Abstract)
class FICSITPOWERARMOR_API UFPAResearchTreeBase : public UFGResearchTree
{
	GENERATED_BODY()
public:
	EFPAResearchTree Category = EFPAResearchTree::Power;

	/** Makes one game node (BPD_ResearchTreeNode) per research in this tree and fills in the icon and unlock condition. */
	void BuildNodes(UClass* NodeClass, TSubclassOf<UFGSchematic> UnlockedBy);

	/** The trees, in the order they are registered. */
	static const TArray<TSubclassOf<UFPAResearchTreeBase>>& GetAll();

protected:
	/** Sets the category and the names and descriptions that go with it. Call from a subclass constructor. */
	void SetCategory(EFPAResearchTree InCategory);
};

/** The Power tree. (Keeps the class name of the single tree in earlier versions, so saves still find it.) */
UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_PowerArmor : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_PowerArmor();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_Movement : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_Movement();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_Protection : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_Protection();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_Hazard : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_Hazard();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_Jetpack : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_Jetpack();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_Flight : public UFPAResearchTreeBase
{
	GENERATED_BODY()
public:
	UFPAResearchTree_Flight();
};
