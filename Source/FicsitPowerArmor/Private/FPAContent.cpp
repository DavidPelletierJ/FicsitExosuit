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
	const TCHAR* WirePath = TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C");
	// Placeholder art until the mod has its own icons.
	const TCHAR* ArmorIconSmallPath = TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_64.IconDesc_HazmatSuit_64");
	const TCHAR* ArmorIconBigPath = TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_256.IconDesc_HazmatSuit_256");
	const TCHAR* BatteryIconSmallPath = TEXT("/Game/FactoryGame/Resource/Parts/Battery/UI/IconDesc_Battery_64.IconDesc_Battery_64");
	const TCHAR* BatteryIconBigPath = TEXT("/Game/FactoryGame/Resource/Parts/Battery/UI/IconDesc_Battery_256.IconDesc_Battery_256");
	const TCHAR* CapacitorIconSmallPath = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedConnector/UI/IconDesc_HighSpeedConnector_64.IconDesc_HighSpeedConnector_64");
	const TCHAR* CapacitorIconBigPath = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedConnector/UI/IconDesc_HighSpeedConnector_256.IconDesc_HighSpeedConnector_256");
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

	FText FormatSigned(float Value, int32 Decimals)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = Decimals;
		Options.AlwaysSign = true;
		return FText::AsNumber(Value, &Options);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Suit

UFPADesc_PowerArmor::UFPADesc_PowerArmor()
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = LOCTEXT("ArmorName", "FICSIT Power Armor");
	mDescription = LOCTEXT("ArmorDesc",
		"A powered body suit with its own energy cell. The cell slowly charges itself while worn.\n"
		"Install modules in the suit's slots to upgrade it.\n\n"
		"Takes the Body slot, in place of the Hazmat Suit.");
	mStackSize = EStackSize::SS_ONE;
	// Normally computed from mStackSize in PostLoad, which never runs for a C++-only item (no asset).
	// Left at 0, the item fits in no inventory slot ("Not Enough Space in Inventory").
	mCachedStackSize = 1;
	mForm = EResourceForm::RF_SOLID;
	mEquipmentClass = AFPAPowerArmor::StaticClass();
}

void UFPADesc_PowerArmor::SetIcons(UTexture2D* Small, UTexture2D* Big)
{
	mSmallIcon = Small;
	mPersistentBigIcon = Big;
}

// ---------------------------------------------------------------------------------------------------------------------
// Modules

UFPAModuleDescriptor::UFPAModuleDescriptor()
{
	mUseDisplayNameAndDescription = true;
	mStackSize = EStackSize::SS_SMALL;
	// See UFPADesc_PowerArmor: no PostLoad for C++-only items. SS_SMALL is 50 in the base game.
	mCachedStackSize = 50;
	mForm = EResourceForm::RF_SOLID;
}

void UFPAModuleDescriptor::SetIcons(UTexture2D* Small, UTexture2D* Big)
{
	mSmallIcon = Small;
	mPersistentBigIcon = Big;
}

void UFPAModuleDescriptor::SetNameAndDescription(const FText& Name, const FText& Flavor)
{
	mDisplayName = Name;
	// Read stats from this object: asking for the class defaults here would recurse while they are being built.
	const FText Stats = GetStatsTextFor(this);
	mDescription = FText::Format(LOCTEXT("ModuleDesc", "{0}\n\n{1}\n\nInstall it in the FICSIT Power Armor's module slots."), Flavor, Stats);
}

FText UFPAModuleDescriptor::GetStatsText(TSubclassOf<UFPAModuleDescriptor> Module)
{
	return GetStatsTextFor(Module ? Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr);
}

FText UFPAModuleDescriptor::GetStatsTextFor(const UFPAModuleDescriptor* Defaults)
{
	if (!Defaults)
	{
		return FText::GetEmpty();
	}
	TArray<FText> Lines;
	if (Defaults->CapacityBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatCapacity", "{0} MJ capacity"), FormatSigned(Defaults->CapacityBonus, 0)));
	}
	if (Defaults->RechargeBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRecharge", "{0} MJ/s recharge"), FormatSigned(Defaults->RechargeBonus, 2)));
	}
	if (Defaults->PassiveDrain != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatDrain", "Uses {0} MJ/s"), FText::AsNumber(Defaults->PassiveDrain)));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

UFPADesc_Module_BatteryCell::UFPADesc_Module_BatteryCell()
{
	CapacityBonus = 100.f;
	SetNameAndDescription(LOCTEXT("BatteryCellName", "Battery Cell Module"),
		LOCTEXT("BatteryCellFlavor", "An extra energy cell for the Power Armor."));
}

UFPADesc_Module_Capacitor::UFPADesc_Module_Capacitor()
{
	RechargeBonus = 0.5f;
	SetNameAndDescription(LOCTEXT("CapacitorName", "Capacitor Module"),
		LOCTEXT("CapacitorFlavor", "Speeds up the Power Armor's built-in charger."));
}

// ---------------------------------------------------------------------------------------------------------------------
// Recipes

UFPARecipeBase::UFPARecipeBase()
{
	mManufactoringDuration = 10.f;
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(WorkshopPath)));
}

void UFPARecipeBase::SetIngredients(const TArray<FItemAmount>& Ingredients)
{
	mIngredients = Ingredients;
}

void UFPARecipeBase::SetProduct(TSubclassOf<UFGItemDescriptor> Item, int32 Amount)
{
	mProduct.Reset();
	mProduct.Add(FItemAmount(Item, Amount));
}

UFPARecipe_PowerArmor::UFPARecipe_PowerArmor()
{
	SetProduct(UFPADesc_PowerArmor::StaticClass());
}

UFPARecipe_Module_BatteryCell::UFPARecipe_Module_BatteryCell()
{
	SetProduct(UFPADesc_Module_BatteryCell::StaticClass());
	mManufactoringDuration = 6.f;
}

UFPARecipe_Module_Capacitor::UFPARecipe_Module_Capacitor()
{
	SetProduct(UFPADesc_Module_Capacitor::StaticClass());
	mManufactoringDuration = 6.f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Milestone

UFPASchematic_PowerArmor::UFPASchematic_PowerArmor()
{
	mType = ESchematicType::EST_Milestone;
	mDisplayName = LOCTEXT("SchematicName", "FICSIT Power Armor");
	mDescription = LOCTEXT("SchematicDesc", "Unlocks the FICSIT Power Armor and its first modules at the Equipment Workshop.");
	mTechTier = 2;
	mTimeToComplete = 120.f;
#if WITH_EDITORONLY_DATA
	mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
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

// ---------------------------------------------------------------------------------------------------------------------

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
	const TSubclassOf<UFGItemDescriptor> Wire = LoadItem(WirePath);

	GetMutableDefault<UFPADesc_PowerArmor>()->SetIcons(LoadTexture(ArmorIconSmallPath), LoadTexture(ArmorIconBigPath));
	GetMutableDefault<UFPADesc_Module_BatteryCell>()->SetIcons(LoadTexture(BatteryIconSmallPath), LoadTexture(BatteryIconBigPath));
	GetMutableDefault<UFPADesc_Module_Capacitor>()->SetIcons(LoadTexture(CapacitorIconSmallPath), LoadTexture(CapacitorIconBigPath));

	GetMutableDefault<UFPARecipe_PowerArmor>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 5),
		FItemAmount(Rotor, 4),
		FItemAmount(Cable, 25),
	});
	GetMutableDefault<UFPARecipe_Module_BatteryCell>()->SetIngredients({
		FItemAmount(Rotor, 3),
		FItemAmount(Cable, 15),
	});
	GetMutableDefault<UFPARecipe_Module_Capacitor>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 2),
		FItemAmount(Wire, 30),
	});

	UFPASchematic_PowerArmor* Schematic = GetMutableDefault<UFPASchematic_PowerArmor>();
	Schematic->SetCostAndIcon({
		FItemAmount(ReinforcedPlate, 100),
		FItemAmount(Rotor, 50),
		FItemAmount(Cable, 200),
	}, LoadTexture(SchematicIconPath));

	// The game's own recipe-unlock Blueprint carries the HUB reward display, so use it rather than a bare C++ unlock.
	if (UClass* UnlockClass = LoadClass<UFGUnlockRecipe>(nullptr, UnlockRecipePath))
	{
		KeepAlive(UnlockClass);
		UFGUnlockRecipe* Unlock = NewObject<UFGUnlockRecipe>(Schematic, UnlockClass, TEXT("UnlockPowerArmorRecipe"));
		KeepAlive(Unlock);
		// The recipe list is protected and its setter is editor-only, so set it through reflection (works in shipping).
		if (FProperty* RecipesProp = UFGUnlockRecipe::StaticClass()->FindPropertyByName(TEXT("mRecipes")))
		{
			*RecipesProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGRecipe>>>(Unlock) = {
				UFPARecipe_PowerArmor::StaticClass(),
				UFPARecipe_Module_BatteryCell::StaticClass(),
				UFPARecipe_Module_Capacitor::StaticClass(),
			};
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
