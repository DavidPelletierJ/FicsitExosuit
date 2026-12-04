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
};

/** Equipment Workshop recipe for the Power Armor. */
UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_PowerArmor : public UFGRecipe
{
	GENERATED_BODY()
public:
	UFPARecipe_PowerArmor();
	void SetIngredients(const TArray<FItemAmount>& Ingredients);
};

/** HUB milestone that unlocks the Power Armor recipe. */
UCLASS()
class FICSITPOWERARMOR_API UFPASchematic_PowerArmor : public UFGSchematic
{
	GENERATED_BODY()
public:
	UFPASchematic_PowerArmor();
	void SetCostAndIcon(const TArray<FItemAmount>& Cost, class UTexture2D* Icon);
	void SetUnlocks(const TArray<class UFGUnlock*>& Unlocks);
};

/**
 * Fills in the parts of the content defaults that point at base-game assets (icons, ingredients, unlocks).
 * Done at game instance INITIALIZATION instead of in constructors, so no game asset loads during module startup.
 */
struct FFPAContent
{
	static void InitializeDefaults();
};
