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
 * What a Power Armor research does to the suit. Fractions are shares (0.1 = 10%). The suit adds up the effects of
 * every research purchased in the world; they apply while the suit has energy, like the modules.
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
	// Movement (sprint and walk apply with or without modules; jump needs Jump Boosters installed)
	float SprintSpeed = 0.f;
	float WalkSpeed = 0.f;
	float JumpVelocity = 0.f;
	float ZiplineSpeed = 0.f;
	float FallCostReduction = 0.f;     // share off Fall Dampeners' energy per landing
	// Protection modules
	float ArmorPerPlate = 0.f;         // added to each Armor Plating's damage reduction
	float ArmorCap = 0.f;              // added to the plating cap
	float HazardCostReduction = 0.f;   // share off Gas Filter and Radiation Shielding energy use
	float ShieldCostReduction = 0.f;   // share off Energy Shield energy use
	float RepairRateBoost = 0.f;       // extra share of Auto-Repair healing
	// Slots
	int32 ExtraSlots = 0;

	void Add(const FFPAResearchEffect& Other);

	/** One line per effect, for research descriptions. */
	FText Describe() const;

	/** Everything researched so far in this world. */
	static FFPAResearchEffect GetPurchased(const UObject* WorldContext);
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

	/** Where the node sits in the MAM tree (column, row; odd columns sit half a row higher), and the research that must be done first. */
	FIntPoint TreeCoordinates = FIntPoint::ZeroValue;
	TArray<TSubclassOf<UFPAResearchSchematic>> Parents;

	/** Fills in cost, icon, the reward card and the dependency on the parent from the table. Called at startup. */
	void Setup(UClass* InfoUnlockClass);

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
class FICSITPOWERARMOR_API UFPAResearch_Zipline1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Zipline2 : public UFPAResearchSchematic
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

/** The "FICSIT Power Armor" tree in the MAM. Its nodes are built at startup (see BuildNodes). */
UCLASS()
class FICSITPOWERARMOR_API UFPAResearchTree_PowerArmor : public UFGResearchTree
{
	GENERATED_BODY()
public:
	UFPAResearchTree_PowerArmor();

	/** Makes one game node (BPD_ResearchTreeNode) per research and fills in the tree's icon and unlock condition. */
	void BuildNodes(UClass* NodeClass, class UTexture2D* Icon, TSubclassOf<UFGSchematic> UnlockedBy);
};
