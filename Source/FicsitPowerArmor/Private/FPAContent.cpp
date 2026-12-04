#include "FPAContent.h"
#include "FPAPowerArmor.h"
#include "FicsitPowerArmorModule.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Engine/Texture2D.h"
#include "FGRadiationSettings.h"
#include "FPAResearch.h"
#include "Unlocks/FGUnlock.h"
#include "GameFramework/DamageType.h"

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
	const TCHAR* ScrewPath = TEXT("/Game/FactoryGame/Resource/Parts/IronScrew/Desc_IronScrew.Desc_IronScrew_C");
	const TCHAR* GeneratorFuelPaths[] = {
		TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Leaves.Desc_Leaves_C"),
		TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Mycelia.Desc_Mycelia_C"),
		TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Wood.Desc_Wood_C"),
		TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_GenericBiomass.Desc_GenericBiomass_C"),
		TEXT("/Game/FactoryGame/Resource/Parts/BioFuel/Desc_Biofuel.Desc_Biofuel_C"),
		TEXT("/Game/FactoryGame/Resource/RawResources/Coal/Desc_Coal.Desc_Coal_C"),
	};
	TArray<TSubclassOf<UFGItemDescriptor>> GeneratorFuels;
	const TCHAR* GasDamageTypePaths[] = {
		TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_PointDamageType_Gas.BP_PointDamageType_Gas_C"),
		TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_RadialDamageType_Gas.BP_RadialDamageType_Gas_C"),
	};
	TArray<TSubclassOf<UDamageType>> GasDamageTypes;
	TSubclassOf<UDamageType> RadiationDamageType;
	const TCHAR* FilterPath = TEXT("/Game/FactoryGame/Resource/Parts/Filter/Desc_Filter.Desc_Filter_C");
	const TCHAR* IodineFilterPath = TEXT("/Game/FactoryGame/Resource/Parts/IodineInfusedFilter/Desc_HazmatFilter.Desc_HazmatFilter_C");
	const TCHAR* InhalerPath = TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/Desc_Medkit.Desc_Medkit_C");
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
	if (Defaults->GeneratorRate > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatGenerator", "Charges up to {0} MJ/s by burning fuel from your inventory\n(Leaves, Mycelia, Wood, Biomass, Solid Biofuel, Coal; {1}% of their energy)"),
			FText::AsNumber(Defaults->GeneratorRate), FText::AsNumber(FMath::RoundToInt(FFPAContent::GeneratorEfficiency * 100.f))));
	}
	if (Defaults->SprintSpeedBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatSprint", "{0}% sprint speed"), FormatSigned(Defaults->SprintSpeedBonus * 100.f, 0)));
	}
	if (Defaults->WalkSpeedBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatWalk", "{0}% walking speed"), FormatSigned(Defaults->WalkSpeedBonus * 100.f, 0)));
	}
	if (Defaults->DrainWhileSprinting > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatSprintDrain", "Uses {0} MJ/s while sprinting"), FText::AsNumber(Defaults->DrainWhileSprinting)));
	}
	if (Defaults->JumpVelocityBonus != 0.f)
	{
		const float HeightBonus = FMath::Square(1.f + Defaults->JumpVelocityBonus) - 1.f;
		Lines.Add(FText::Format(LOCTEXT("StatJump", "{0}% jump height"), FormatSigned(HeightBonus * 100.f, 0)));
	}
	if (Defaults->EnergyPerJump > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatJumpCost", "Uses {0} MJ per jump"), FText::AsNumber(Defaults->EnergyPerJump)));
	}
	if (Defaults->ZiplineSpeedBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatZipline", "{0}% zipline speed"), FormatSigned(Defaults->ZiplineSpeedBonus * 100.f, 0)));
	}
	if (Defaults->DrainWhileZiplining > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatZiplineDrain", "Uses {0} MJ/s on a zipline"), FText::AsNumber(Defaults->DrainWhileZiplining)));
	}
	if (Defaults->bPreventsFallDamage)
	{
		Lines.Add(FText::Format(LOCTEXT("StatFall", "No fall damage (uses {0} MJ per hard landing)"), FText::AsNumber(Defaults->EnergyPerFallBlocked)));
	}
	if (Defaults->DamageReduction != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatArmor", "{0}% damage from attacks and hits (no energy needed; plates stack up to {1}%)"),
			FormatSigned(-Defaults->DamageReduction * 100.f, 0), FText::AsNumber(FMath::RoundToInt(FFPAContent::MaxDamageReduction * 100.f))));
	}
	if (Defaults->bBlocksGas)
	{
		Lines.Add(FText::Format(LOCTEXT("StatGas", "Blocks poison gas damage (uses {0} MJ per point blocked)"), FText::AsNumber(Defaults->EnergyPerHazardDamage)));
	}
	if (Defaults->bBlocksRadiation)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRadiation", "Blocks radiation damage (uses {0} MJ per point blocked)"), FText::AsNumber(Defaults->EnergyPerHazardDamage)));
	}
	if (Defaults->ShieldEnergyPerDamage > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatShield", "Absorbs damage from attacks and hits with suit energy ({0} MJ per point)"), FText::AsNumber(Defaults->ShieldEnergyPerDamage)));
	}
	if (Defaults->RepairRate > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRepair", "Heals {0} health per second after {1} s without taking damage ({2} MJ per point; only while the suit is above {3}% energy)"),
			FText::AsNumber(Defaults->RepairRate), FText::AsNumber(FFPAContent::RepairDelay), FText::AsNumber(Defaults->EnergyPerHealthRepaired),
			FText::AsNumber(FMath::RoundToInt(FFPAContent::RepairReserve * 100.f))));
	}
	if (Defaults->DrainWhileSprinting > 0.f || Defaults->EnergyPerJump > 0.f || Defaults->DrainWhileZiplining > 0.f || Defaults->bPreventsFallDamage
		|| Defaults->bBlocksGas || Defaults->bBlocksRadiation || Defaults->ShieldEnergyPerDamage > 0.f || Defaults->RepairRate > 0.f)
	{
		Lines.Add(LOCTEXT("StatNeedsPower", "Does nothing while the suit is out of energy"));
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

UFPADesc_Module_FuelGenerator::UFPADesc_Module_FuelGenerator()
{
	GeneratorRate = 2.f;
	SetNameAndDescription(LOCTEXT("FuelGeneratorName", "Fuel Generator Module"),
		LOCTEXT("FuelGeneratorFlavor", "A compact burner that keeps the Power Armor charged from the fuel you carry."));
}

UFPADesc_Module_SprintServos::UFPADesc_Module_SprintServos()
{
	SprintSpeedBonus = 0.5f;
	WalkSpeedBonus = 0.25f;
	DrainWhileSprinting = 1.f;
	SetNameAndDescription(LOCTEXT("SprintServosName", "Sprint Servos Module"),
		LOCTEXT("SprintServosFlavor", "Powered leg actuators that push your stride further."));
}

UFPADesc_Module_JumpBoosters::UFPADesc_Module_JumpBoosters()
{
	JumpVelocityBonus = 0.15f;
	EnergyPerJump = 2.f;
	SetNameAndDescription(LOCTEXT("JumpBoostersName", "Jump Boosters Module"),
		LOCTEXT("JumpBoostersFlavor", "Short bursts from the suit's calf thrusters lift every jump."));
}

UFPADesc_Module_ZiplineAccelerator::UFPADesc_Module_ZiplineAccelerator()
{
	ZiplineSpeedBonus = 0.5f;
	DrainWhileZiplining = 1.f;
	SetNameAndDescription(LOCTEXT("ZiplineAcceleratorName", "Zipline Accelerator Module"),
		LOCTEXT("ZiplineAcceleratorFlavor", "Feeds suit power into your zipline grip for a faster ride."));
}

UFPADesc_Module_FallDampeners::UFPADesc_Module_FallDampeners()
{
	bPreventsFallDamage = true;
	EnergyPerFallBlocked = 5.f;
	SetNameAndDescription(LOCTEXT("FallDampenersName", "Fall Dampeners Module"),
		LOCTEXT("FallDampenersFlavor", "Shock absorbers in the suit's legs soak up hard landings."));
}

UFPADesc_Module_ArmorPlating::UFPADesc_Module_ArmorPlating()
{
	DamageReduction = 0.2f;
	SetNameAndDescription(LOCTEXT("ArmorPlatingName", "Armor Plating Module"),
		LOCTEXT("ArmorPlatingFlavor", "Reinforced plates bolted over the suit's vital areas."));
}

UFPADesc_Module_GasFilter::UFPADesc_Module_GasFilter()
{
	bBlocksGas = true;
	EnergyPerHazardDamage = 0.1f;
	SetNameAndDescription(LOCTEXT("GasFilterName", "Gas Filter Module"),
		LOCTEXT("GasFilterFlavor", "A powered air scrubber that keeps poison gas out of the suit. Frees your Head slot from the Gas Mask."));
}

UFPADesc_Module_RadiationShielding::UFPADesc_Module_RadiationShielding()
{
	bBlocksRadiation = true;
	EnergyPerHazardDamage = 0.1f;
	SetNameAndDescription(LOCTEXT("RadiationShieldingName", "Radiation Shielding Module"),
		LOCTEXT("RadiationShieldingFlavor", "An iodine-infused lining with a powered field that turns away radiation."));
}

UFPADesc_Module_EnergyShield::UFPADesc_Module_EnergyShield()
{
	ShieldEnergyPerDamage = 2.f;
	SetNameAndDescription(LOCTEXT("EnergyShieldName", "Energy Shield Module"),
		LOCTEXT("EnergyShieldFlavor", "Projects a thin field around the suit that soaks up hits with stored energy."));
}

UFPADesc_Module_AutoRepair::UFPADesc_Module_AutoRepair()
{
	RepairRate = 1.f;
	EnergyPerHealthRepaired = 0.5f;
	SetNameAndDescription(LOCTEXT("AutoRepairName", "Auto-Repair Module"),
		LOCTEXT("AutoRepairFlavor", "Medical micro-injectors that patch you up when you get a moment's rest."));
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

UFPARecipe_Module_FuelGenerator::UFPARecipe_Module_FuelGenerator()
{
	SetProduct(UFPADesc_Module_FuelGenerator::StaticClass());
	mManufactoringDuration = 8.f;
}

UFPARecipe_Module_SprintServos::UFPARecipe_Module_SprintServos()
{
	SetProduct(UFPADesc_Module_SprintServos::StaticClass());
	mManufactoringDuration = 6.f;
}

UFPARecipe_Module_JumpBoosters::UFPARecipe_Module_JumpBoosters()
{
	SetProduct(UFPADesc_Module_JumpBoosters::StaticClass());
	mManufactoringDuration = 6.f;
}

UFPARecipe_Module_ZiplineAccelerator::UFPARecipe_Module_ZiplineAccelerator()
{
	SetProduct(UFPADesc_Module_ZiplineAccelerator::StaticClass());
	mManufactoringDuration = 6.f;
}

UFPARecipe_Module_FallDampeners::UFPARecipe_Module_FallDampeners()
{
	SetProduct(UFPADesc_Module_FallDampeners::StaticClass());
	mManufactoringDuration = 6.f;
}

UFPARecipe_Module_ArmorPlating::UFPARecipe_Module_ArmorPlating()
{
	SetProduct(UFPADesc_Module_ArmorPlating::StaticClass());
	mManufactoringDuration = 8.f;
}

UFPARecipe_Module_GasFilter::UFPARecipe_Module_GasFilter()
{
	SetProduct(UFPADesc_Module_GasFilter::StaticClass());
	mManufactoringDuration = 8.f;
}

UFPARecipe_Module_RadiationShielding::UFPARecipe_Module_RadiationShielding()
{
	SetProduct(UFPADesc_Module_RadiationShielding::StaticClass());
	mManufactoringDuration = 8.f;
}

UFPARecipe_Module_EnergyShield::UFPARecipe_Module_EnergyShield()
{
	SetProduct(UFPADesc_Module_EnergyShield::StaticClass());
	mManufactoringDuration = 8.f;
}

UFPARecipe_Module_AutoRepair::UFPARecipe_Module_AutoRepair()
{
	SetProduct(UFPADesc_Module_AutoRepair::StaticClass());
	mManufactoringDuration = 8.f;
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

const TArray<TSubclassOf<UFGItemDescriptor>>& FFPAContent::GetGeneratorFuels()
{
	return GeneratorFuels;
}

const TArray<TSubclassOf<UDamageType>>& FFPAContent::GetGasDamageTypes()
{
	return GasDamageTypes;
}

TSubclassOf<UDamageType> FFPAContent::GetRadiationDamageType()
{
	return RadiationDamageType;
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
	const TSubclassOf<UFGItemDescriptor> Wire = LoadItem(WirePath);

	GetMutableDefault<UFPADesc_PowerArmor>()->SetIcons(LoadTexture(ArmorIconSmallPath), LoadTexture(ArmorIconBigPath));
	GetMutableDefault<UFPADesc_Module_BatteryCell>()->SetIcons(LoadTexture(BatteryIconSmallPath), LoadTexture(BatteryIconBigPath));
	GetMutableDefault<UFPADesc_Module_Capacitor>()->SetIcons(LoadTexture(CapacitorIconSmallPath), LoadTexture(CapacitorIconBigPath));

	// Placeholder icons borrowed from base-game items: /Game/FactoryGame/<Folder>/UI/IconDesc_<Name>_64 and _256.
	auto SetModuleIcons = [](UFPAModuleDescriptor* Module, const FString& Folder, const FString& Name)
	{
		const FString Base = FString::Printf(TEXT("/Game/FactoryGame/%s/UI/IconDesc_%s"), *Folder, *Name);
		Module->SetIcons(
			LoadTexture(*FString::Printf(TEXT("%s_64.IconDesc_%s_64"), *Base, *Name)),
			LoadTexture(*FString::Printf(TEXT("%s_256.IconDesc_%s_256"), *Base, *Name)));
	};
	SetModuleIcons(GetMutableDefault<UFPADesc_Module_FuelGenerator>(), TEXT("Resource/Parts/SolidBiofuel"), TEXT("SolidBiofuel"));
	SetModuleIcons(GetMutableDefault<UFPADesc_Module_SprintServos>(), TEXT("Resource/Parts/Rotor"), TEXT("Rotor"));
	SetModuleIcons(GetMutableDefault<UFPADesc_Module_JumpBoosters>(), TEXT("Equipment/JumpingStilts"), TEXT("SprintingStilts"));
	SetModuleIcons(GetMutableDefault<UFPADesc_Module_ZiplineAccelerator>(), TEXT("Equipment/Zipline"), TEXT("Zipline"));
	SetModuleIcons(GetMutableDefault<UFPADesc_Module_FallDampeners>(), TEXT("Resource/Parts/ModularFrame"), TEXT("ModularFrame"));

	// Single-texture placeholders (the game uses its 256 px icon as both small and big icon for these items).
	auto SetModuleIcon = [](UFPAModuleDescriptor* Module, const TCHAR* Path)
	{
		UTexture2D* Texture = LoadTexture(Path);
		Module->SetIcons(Texture, Texture);
	};
	SetModuleIcon(GetMutableDefault<UFPADesc_Module_ArmorPlating>(), TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/UI/IconDesc_ReinforcedIronPlates_256.IconDesc_ReinforcedIronPlates_256"));
	SetModuleIcon(GetMutableDefault<UFPADesc_Module_GasFilter>(), TEXT("/Game/FactoryGame/Resource/Parts/Filter/UI/IconDesc_GasMaskFilter_256.IconDesc_GasMaskFilter_256"));
	SetModuleIcon(GetMutableDefault<UFPADesc_Module_RadiationShielding>(), TEXT("/Game/FactoryGame/Resource/Parts/IodineInfusedFilter/UI/IconDesc_HazmatFilter_256.IconDesc_HazmatFilter_256"));
	SetModuleIcon(GetMutableDefault<UFPADesc_Module_EnergyShield>(), TEXT("/Game/FactoryGame/Resource/Parts/Stator/UI/IconDesc_Stator_256.IconDesc_Stator_256"));
	SetModuleIcon(GetMutableDefault<UFPADesc_Module_AutoRepair>(), TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/UI/Inhaler_256.Inhaler_256"));

	const TSubclassOf<UFGItemDescriptor> Screw = LoadItem(ScrewPath);

	// Fuel Generator fuels, cheapest first so the valuable ones last longest.
	GeneratorFuels.Reset();
	for (const TCHAR* FuelPath : GeneratorFuelPaths)
	{
		if (const TSubclassOf<UFGItemDescriptor> Fuel = LoadItem(FuelPath))
		{
			GeneratorFuels.Add(Fuel);
		}
	}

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
	GetMutableDefault<UFPARecipe_Module_FuelGenerator>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 3),
		FItemAmount(Rotor, 4),
		FItemAmount(Wire, 20),
	});
	GetMutableDefault<UFPARecipe_Module_SprintServos>()->SetIngredients({
		FItemAmount(Rotor, 4),
		FItemAmount(Screw, 40),
	});
	GetMutableDefault<UFPARecipe_Module_JumpBoosters>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 2),
		FItemAmount(Rotor, 4),
	});
	GetMutableDefault<UFPARecipe_Module_ZiplineAccelerator>()->SetIngredients({
		FItemAmount(Rotor, 2),
		FItemAmount(Cable, 20),
	});
	GetMutableDefault<UFPARecipe_Module_FallDampeners>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 4),
		FItemAmount(Screw, 50),
	});

	const TSubclassOf<UFGItemDescriptor> GasMaskFilter = LoadItem(FilterPath);
	const TSubclassOf<UFGItemDescriptor> IodineFilter = LoadItem(IodineFilterPath);
	const TSubclassOf<UFGItemDescriptor> Inhaler = LoadItem(InhalerPath);
	GetMutableDefault<UFPARecipe_Module_ArmorPlating>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 8),
		FItemAmount(Screw, 60),
	});
	GetMutableDefault<UFPARecipe_Module_GasFilter>()->SetIngredients({
		FItemAmount(GasMaskFilter, 5),
		FItemAmount(ReinforcedPlate, 2),
		FItemAmount(Wire, 20),
	});
	GetMutableDefault<UFPARecipe_Module_RadiationShielding>()->SetIngredients({
		FItemAmount(IodineFilter, 5),
		FItemAmount(ReinforcedPlate, 4),
	});
	GetMutableDefault<UFPARecipe_Module_EnergyShield>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 4),
		FItemAmount(Rotor, 6),
		FItemAmount(Cable, 40),
	});
	GetMutableDefault<UFPARecipe_Module_AutoRepair>()->SetIngredients({
		FItemAmount(Inhaler, 5),
		FItemAmount(Rotor, 2),
		FItemAmount(Wire, 20),
	});

	// What the protection modules block: the Gas Mask's gas damage types, and the radiation settings' damage type.
	GasDamageTypes.Reset();
	for (const TCHAR* GasPath : GasDamageTypePaths)
	{
		if (UClass* GasType = LoadClass<UDamageType>(nullptr, GasPath))
		{
			KeepAlive(GasType);
			GasDamageTypes.Add(GasType);
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("Missing gas damage type %s"), GasPath);
		}
	}
	RadiationDamageType = GetDefault<UFGRadiationSettings>()->mRadiationDamageType.LoadSynchronous();
	KeepAlive(RadiationDamageType);
	if (!RadiationDamageType)
	{
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("Radiation damage type not found; Radiation Shielding will not work"));
	}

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
				UFPARecipe_Module_FuelGenerator::StaticClass(),
				UFPARecipe_Module_SprintServos::StaticClass(),
				UFPARecipe_Module_JumpBoosters::StaticClass(),
				UFPARecipe_Module_ZiplineAccelerator::StaticClass(),
				UFPARecipe_Module_FallDampeners::StaticClass(),
				UFPARecipe_Module_ArmorPlating::StaticClass(),
				UFPARecipe_Module_GasFilter::StaticClass(),
				UFPARecipe_Module_RadiationShielding::StaticClass(),
				UFPARecipe_Module_EnergyShield::StaticClass(),
				UFPARecipe_Module_AutoRepair::StaticClass(),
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

	// MAM research: speed upgrades for the suit, in their own tree that opens with the Power Armor milestone.
	UClass* InfoOnlyUnlock = LoadClass<UFGUnlock>(nullptr, TEXT("/Game/FactoryGame/Unlocks/BP_UnlockInfoOnly.BP_UnlockInfoOnly_C"));
	KeepAlive(InfoOnlyUnlock);
	const TSubclassOf<UFGItemDescriptor> ModularFrame = LoadItem(TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/Desc_ModularFrame.Desc_ModularFrame_C"));
	const TSubclassOf<UFGItemDescriptor> Motor = LoadItem(TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C"));
	const TSubclassOf<UFGItemDescriptor> Quickwire = LoadItem(TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C"));
	GetMutableDefault<UFPAResearch_Actuators1>()->Setup({ FItemAmount(Rotor, 25), FItemAmount(Wire, 100) },
		LoadTexture(TEXT("/Game/FactoryGame/Resource/Parts/Rotor/UI/IconDesc_Rotor_256.IconDesc_Rotor_256")), InfoOnlyUnlock);
	GetMutableDefault<UFPAResearch_Actuators2>()->Setup({ FItemAmount(ModularFrame, 10), FItemAmount(Rotor, 25) },
		LoadTexture(TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/UI/IconDesc_ModularFrame_256.IconDesc_ModularFrame_256")), InfoOnlyUnlock);
	GetMutableDefault<UFPAResearch_Actuators3>()->Setup({ FItemAmount(Motor, 10), FItemAmount(Quickwire, 100) },
		LoadTexture(TEXT("/Game/FactoryGame/Resource/Parts/Motor/UI/IconDesc_Engine_256.IconDesc_Engine_256")), InfoOnlyUnlock);
	GetMutableDefault<UFPAResearch_ZiplineMotors>()->Setup({ FItemAmount(Rotor, 20), FItemAmount(Cable, 200) },
		LoadTexture(TEXT("/Game/FactoryGame/Equipment/Zipline/UI/IconDesc_Zipline_256.IconDesc_Zipline_256")), InfoOnlyUnlock);
	UClass* ResearchNodeClass = LoadClass<UFGResearchTreeNode>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C"));
	KeepAlive(ResearchNodeClass);
	GetMutableDefault<UFPAResearchTree_PowerArmor>()->BuildNodes(ResearchNodeClass, LoadTexture(SchematicIconPath), UFPASchematic_PowerArmor::StaticClass());


	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Power Armor content initialized"));
}

#undef LOCTEXT_NAMESPACE
