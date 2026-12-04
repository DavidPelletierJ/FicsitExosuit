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

	/** Sprint speed bonus as a fraction of the base sprint speed (0.25 = +25%). */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float SprintSpeedBonus = 0.f;

	/** Walking speed bonus as a fraction of the base walk speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float WalkSpeedBonus = 0.f;

	/** MJ per second while sprinting. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float DrainWhileSprinting = 0.f;

	/** Jump velocity bonus as a fraction of the base jump velocity. Jump height grows with its square. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float JumpVelocityBonus = 0.f;

	/** MJ per jump. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float EnergyPerJump = 0.f;

	/** Zipline speed bonus as a fraction of the base zipline speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float ZiplineSpeedBonus = 0.f;

	/** MJ per second while on a zipline. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float DrainWhileZiplining = 0.f;

	/** Cancels fall damage. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	bool bPreventsFallDamage = false;

	/** MJ per landing whose damage was cancelled. */
	UPROPERTY(EditDefaultsOnly, Category = "Module|Mobility")
	float EnergyPerFallBlocked = 0.f;

	/** One line per stat, e.g. "+100 MJ capacity". */
	static FText GetStatsText(TSubclassOf<UFPAModuleDescriptor> Module);
	static FText GetStatsTextFor(const UFPAModuleDescriptor* Module);

protected:
	/** Sets name and description; the description gets the stat lines appended. Call at the end of a subclass constructor. */
	void SetNameAndDescription(const FText& Name, const FText& Flavor);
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
class FICSITPOWERARMOR_API UFPADesc_Module_ZiplineAccelerator : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_ZiplineAccelerator();
};

UCLASS()
class FICSITPOWERARMOR_API UFPADesc_Module_FallDampeners : public UFPAModuleDescriptor
{
	GENERATED_BODY()
public:
	UFPADesc_Module_FallDampeners();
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
class FICSITPOWERARMOR_API UFPARecipe_Module_ZiplineAccelerator : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_ZiplineAccelerator();
};

UCLASS()
class FICSITPOWERARMOR_API UFPARecipe_Module_FallDampeners : public UFPARecipeBase
{
	GENERATED_BODY()
public:
	UFPARecipe_Module_FallDampeners();
};

/** HUB milestone that unlocks the Power Armor and its first modules. */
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

	/** Items the Fuel Generator module may burn, in the order it uses them up. Filled in by InitializeDefaults. */
	static const TArray<TSubclassOf<UFGItemDescriptor>>& GetGeneratorFuels();

	/** Share of a fuel item's energy value the Fuel Generator turns into suit energy. */
	static constexpr float GeneratorEfficiency = 0.5f;
};
