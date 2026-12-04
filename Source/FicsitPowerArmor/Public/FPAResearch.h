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
 * MAM research for the Power Armor. Each one adds its bonuses to the suit once researched (for everyone, like any
 * other research), on top of what the installed modules give. Bonuses only apply while the suit has energy.
 */
UCLASS(Abstract)
class FICSITPOWERARMOR_API UFPAResearchSchematic : public UFGSchematic
{
	GENERATED_BODY()
public:
	UFPAResearchSchematic();

	/** Sprint speed bonus as a fraction of the base sprint speed. */
	float SprintSpeedBonus = 0.f;
	/** Walking speed bonus as a fraction of the base walk speed. */
	float WalkSpeedBonus = 0.f;
	/** Zipline speed bonus as a fraction of the base zipline speed. */
	float ZiplineSpeedBonus = 0.f;

	/** Where the node sits in the MAM tree (column, row), and the research that must be done first. */
	FIntPoint TreeCoordinates = FIntPoint::ZeroValue;
	TSubclassOf<UFPAResearchSchematic> Parent;

	/** Fills in cost, icon, the "what you get" card and the dependency on Parent. Called at startup. */
	void Setup(const TArray<FItemAmount>& Cost, class UTexture2D* Icon, UClass* InfoUnlockClass);

	/** All the Power Armor research, in tree order. */
	static const TArray<TSubclassOf<UFPAResearchSchematic>>& GetAll();

protected:
	void SetNameAndDescription(const FText& Name, const FText& Description);
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Actuators1 : public UFPAResearchSchematic
{
	GENERATED_BODY()
public:
	UFPAResearch_Actuators1();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Actuators2 : public UFPAResearchSchematic
{
	GENERATED_BODY()
public:
	UFPAResearch_Actuators2();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_Actuators3 : public UFPAResearchSchematic
{
	GENERATED_BODY()
public:
	UFPAResearch_Actuators3();
};

UCLASS()
class FICSITPOWERARMOR_API UFPAResearch_ZiplineMotors : public UFPAResearchSchematic
{
	GENERATED_BODY()
public:
	UFPAResearch_ZiplineMotors();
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

/** Research bonuses added up for the suit. */
struct FFPAResearchBonuses
{
	float SprintSpeedBonus = 0.f;
	float WalkSpeedBonus = 0.f;
	float ZiplineSpeedBonus = 0.f;

	/** The bonuses of every Power Armor research purchased in this world. */
	static FFPAResearchBonuses Get(const UObject* WorldContext);
};
