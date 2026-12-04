#include "FPAContent.h"
#include "FPAPowerArmor.h"
#include "FicsitPowerArmorModule.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	// Base-game assets, referenced in place (nothing copied into the mod).
	// Equipment Workshop recipes are "produced in" the workshop component, not the building (same as Recipe_HazmatSuit).
	const TCHAR* WorkshopPath = TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C");
	const TCHAR* UnlockRecipePath = TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C");
	const TCHAR* ReinforcedPlatePath = TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/Desc_IronPlateReinforced.Desc_IronPlateReinforced_C");
	const TCHAR* RotorPath = TEXT("/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C");
	const TCHAR* CablePath = TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C");
	// Placeholder art until the mod has its own icons.
	const TCHAR* IconSmallPath = TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_64.IconDesc_HazmatSuit_64");
	const TCHAR* IconBigPath = TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_256.IconDesc_HazmatSuit_256");
	const TCHAR* SchematicIconPath = TEXT("/Game/FactoryGame/Buildable/Factory/TradingPost/UI/SchematicIcons/TXUI_SIcon_HazmatSuit.TXUI_SIcon_HazmatSuit");

	/**
	 * Native class defaults are created before the game closes its "disregard for GC" pool, and the garbage
	 * collector never scans objects in that pool. So anything we hang off a CDO at runtime is invisible to GC
	 * and would be freed on the next collection (that crashed SML on world load). Root it instead.
	 */
	void KeepAlive(UObject* Object)
	{
		if (Object && !Object->IsRooted())
		{
			Object->AddToRoot();
		}
	}

	TSubclassOf<UFGItemDescriptor> LoadItem(const TCHAR* Path)
	{
		UClass* Class = LoadClass<UFGItemDescriptor>(nullptr, Path);
		if (!Class)
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("Missing base-game item %s"), Path);
		}
		KeepAlive(Class);
		return Class;
	}

	UTexture2D* LoadTexture(const TCHAR* Path)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, Path);
		if (!Texture)
		{
			UE_LOG(LogFicsitPowerArmor, Warning, TEXT("Missing base-game texture %s"), Path);
		}
		KeepAlive(Texture);
		return Texture;
	}
}

UFPADesc_PowerArmor::UFPADesc_PowerArmor()
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = LOCTEXT("ArmorName", "FICSIT Power Armor");
	mDescription = LOCTEXT("ArmorDesc",
		"A powered body suit with its own energy cell. The cell slowly charges itself while worn.\n\n"
		"Takes the Body slot, in place of the Hazmat Suit.");
	mStackSize = EStackSize::SS_ONE;
	// Normally computed from mStackSize in PostLoad, which never runs for a C++-only item (no asset).
	// Left at 0, the item fits in no inventory slot ("Not Enough Space in Inventory").
	mCachedStackSize = 1;
	mForm = EResourceForm::RF_SOLID;
	mEquipmentClass = AFPAPowerArmor::StaticClass();
}

UFPARecipe_PowerArmor::UFPARecipe_PowerArmor()
{
	mProduct.Add(FItemAmount(UFPADesc_PowerArmor::StaticClass(), 1));
	mManufactoringDuration = 10.f;
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(WorkshopPath)));
}

UFPASchematic_PowerArmor::UFPASchematic_PowerArmor()
{
	mType = ESchematicType::EST_Milestone;
	mDisplayName = LOCTEXT("SchematicName", "FICSIT Power Armor");
	mDescription = LOCTEXT("SchematicDesc", "Unlocks the FICSIT Power Armor at the Equipment Workshop.");
	mTechTier = 2;
	mTimeToComplete = 120.f;
#if WITH_EDITORONLY_DATA
	mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
}

void UFPADesc_PowerArmor::SetIcons(UTexture2D* Small, UTexture2D* Big)
{
	mSmallIcon = Small;
	mPersistentBigIcon = Big;
}

void UFPARecipe_PowerArmor::SetIngredients(const TArray<FItemAmount>& Ingredients)
{
	mIngredients = Ingredients;
}

void UFPASchematic_PowerArmor::SetCostAndIcon(const TArray<FItemAmount>& Cost, UTexture2D* Icon)
{
	mCost = Cost;
	mSmallSchematicIcon = Icon;
	mSchematicIcon.SetResourceObject(Icon);
	mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);
}

void UFPASchematic_PowerArmor::SetUnlocks(const TArray<UFGUnlock*>& Unlocks)
{
	mUnlocks.Reset();
	for (UFGUnlock* Unlock : Unlocks)
	{
		mUnlocks.Add(Unlock);
	}
}

void FFPAContent::InitializeDefaults()
{
	static bool bDone = false;
	if (bDone)
	{
		return;
	}
	bDone = true;

	const TSubclassOf<UFGItemDescriptor> ReinforcedPlate = LoadItem(ReinforcedPlatePath);
	const TSubclassOf<UFGItemDescriptor> Rotor = LoadItem(RotorPath);
	const TSubclassOf<UFGItemDescriptor> Cable = LoadItem(CablePath);
	UTexture2D* IconSmall = LoadTexture(IconSmallPath);
	UTexture2D* IconBig = LoadTexture(IconBigPath);
	UTexture2D* SchematicIcon = LoadTexture(SchematicIconPath);

	GetMutableDefault<UFPADesc_PowerArmor>()->SetIcons(IconSmall, IconBig);

	GetMutableDefault<UFPARecipe_PowerArmor>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 5),
		FItemAmount(Rotor, 4),
		FItemAmount(Cable, 25),
	});

	UFPASchematic_PowerArmor* Schematic = GetMutableDefault<UFPASchematic_PowerArmor>();
	Schematic->SetCostAndIcon({
		FItemAmount(ReinforcedPlate, 100),
		FItemAmount(Rotor, 50),
		FItemAmount(Cable, 200),
	}, SchematicIcon);

	// The game's own recipe-unlock Blueprint carries the HUB reward display, so use it rather than a bare C++ unlock.
	if (UClass* UnlockClass = LoadClass<UFGUnlockRecipe>(nullptr, UnlockRecipePath))
	{
		KeepAlive(UnlockClass);
		UFGUnlockRecipe* Unlock = NewObject<UFGUnlockRecipe>(Schematic, UnlockClass, TEXT("UnlockPowerArmorRecipe"));
		KeepAlive(Unlock);
		// The recipe list is protected and its setter is editor-only, so set it through reflection (works in shipping).
		if (FProperty* RecipesProp = UFGUnlockRecipe::StaticClass()->FindPropertyByName(TEXT("mRecipes")))
		{
			*RecipesProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGRecipe>>>(Unlock) = { UFPARecipe_PowerArmor::StaticClass() };
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("UFGUnlockRecipe::mRecipes not found; the milestone will unlock nothing"));
		}
		Schematic->SetUnlocks({ Unlock });
	}
	else
	{
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("Missing %s; the milestone will unlock nothing"), UnlockRecipePath);
	}

	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Power Armor content initialized"));
}

#undef LOCTEXT_NAMESPACE
