#include "FPAContent.h"
#include "FPASettings.h"
#include "FPAPowerArmor.h"
#include "FicsitPowerArmorModule.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Engine/Texture2D.h"
#include "FGRadiationSettings.h"
#include "FPAResearch.h"
#include "FPAIcons.h"
#include "Unlocks/FGUnlock.h"
#include "GameFramework/DamageType.h"
#include "FGRecipeManager.h"
#include "FGChatManager.h"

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
	// Fuel Generator fuels, least energy first: with several turned on, the cheap ones burn first so the valuable ones last.
	// The plain biomass-and-coal set is on by default; the rest wait until the wearer turns them on in the module screen.
	struct FFuelPath
	{
		const TCHAR* Path;
		bool bOnByDefault;
	};
	const FFuelPath GeneratorFuelPaths[] = {
		{ TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Leaves.Desc_Leaves_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Mycelia.Desc_Mycelia_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Wood.Desc_Wood_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_GenericBiomass.Desc_GenericBiomass_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/PetroleumCoke/Desc_PetroleumCoke.Desc_PetroleumCoke_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/RawResources/Coal/Desc_Coal.Desc_Coal_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/BioFuel/Desc_Biofuel.Desc_Biofuel_C"), true },
		{ TEXT("/Game/FactoryGame/Resource/Parts/CompactedCoal/Desc_CompactedCoal.Desc_CompactedCoal_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/Fuel/Desc_Fuel.Desc_Fuel_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/BioFuel/Desc_PackagedBiofuel.Desc_PackagedBiofuel_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/Turbofuel/Desc_TurboFuel.Desc_TurboFuel_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/Battery/Desc_Battery.Desc_Battery_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/RocketFuel/Desc_PackagedRocketFuel.Desc_PackagedRocketFuel_C"), false },
		{ TEXT("/Game/FactoryGame/Resource/Parts/IonizedFuel/Desc_PackagedIonizedFuel.Desc_PackagedIonizedFuel_C"), false },
	};
	TArray<TSubclassOf<UFGItemDescriptor>> GeneratorFuels;
	TArray<TSubclassOf<UFGItemDescriptor>> DefaultGeneratorFuels;
	const TCHAR* GasDamageTypePaths[] = {
		TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_PointDamageType_Gas.BP_PointDamageType_Gas_C"),
		TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_RadialDamageType_Gas.BP_RadialDamageType_Gas_C"),
	};
	TArray<TSubclassOf<UDamageType>> GasDamageTypes;
	TSubclassOf<UDamageType> RadiationDamageType;
	const TCHAR* PlasticPath = TEXT("/Game/FactoryGame/Resource/Parts/Plastic/Desc_Plastic.Desc_Plastic_C");
	const TCHAR* RubberPath = TEXT("/Game/FactoryGame/Resource/Parts/Rubber/Desc_Rubber.Desc_Rubber_C");
	const TCHAR* FilterPath = TEXT("/Game/FactoryGame/Resource/Parts/Filter/Desc_Filter.Desc_Filter_C");
	const TCHAR* IodineFilterPath = TEXT("/Game/FactoryGame/Resource/Parts/IodineInfusedFilter/Desc_HazmatFilter.Desc_HazmatFilter_C");
	const TCHAR* InhalerPath = TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/Desc_Medkit.Desc_Medkit_C");
	const TCHAR* ModularFramePath = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/Desc_ModularFrame.Desc_ModularFrame_C");
	const TCHAR* CopperSheetPath = TEXT("/Game/FactoryGame/Resource/Parts/CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C");
	const TCHAR* SteelPipePath = TEXT("/Game/FactoryGame/Resource/Parts/SteelPipe/Desc_SteelPipe.Desc_SteelPipe_C");
	const TCHAR* EncasedBeamPath = TEXT("/Game/FactoryGame/Resource/Parts/SteelPlateReinforced/Desc_SteelPlateReinforced.Desc_SteelPlateReinforced_C");
	const TCHAR* MotorPath = TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C");
	const TCHAR* FabricPath = TEXT("/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Fabric.Desc_Fabric_C");
	const TCHAR* AlcladPath = TEXT("/Game/FactoryGame/Resource/Parts/AluminumPlate/Desc_AluminumPlate.Desc_AluminumPlate_C");
	const TCHAR* AluminumCasingPath = TEXT("/Game/FactoryGame/Resource/Parts/AluminumCasing/Desc_AluminumCasing.Desc_AluminumCasing_C");
	const TCHAR* ComputerPath = TEXT("/Game/FactoryGame/Resource/Parts/Computer/Desc_Computer.Desc_Computer_C");
	const TCHAR* HeavyFramePath = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/Desc_ModularFrameHeavy.Desc_ModularFrameHeavy_C");
	const TCHAR* QuickwirePath = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C");

	// What the late modules wait for (see FFPAContent::UnlockLateModules).
	const TCHAR* GasFilterRecipePath = TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_FilterGasMask.Recipe_FilterGasMask_C");
	const TCHAR* IodineFilterRecipePath = TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_FilterHazmat.Recipe_FilterHazmat_C");
	const TCHAR* JetpackRecipePath = TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_JetPack.Recipe_JetPack_C");
	const TCHAR* InhalerRecipePaths[] = {
		TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_MedicinalInhaler.Recipe_MedicinalInhaler_C"),
		TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_MedicinalInhalerAlienOrgans.Recipe_MedicinalInhalerAlienOrgans_C"),
		TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_NutritionalInhaler.Recipe_NutritionalInhaler_C"),
		TEXT("/Game/FactoryGame/Recipes/Equipment/Recipe_TherapeuticInhaler.Recipe_TherapeuticInhaler_C"),
	};
	// Placeholder art until the mod has its own icons.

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
	mDisplayName = LOCTEXT("ArmorName", "FICSIT Exosuit");
	// Replaced at startup (SetUpgradeText).
	mDescription = LOCTEXT("ArmorDesc", "A powered body suit with its own energy cell. The cell slowly charges itself while worn.");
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

void UFPADesc_PowerArmor::SetUpgradeText(const FText& Upgrades)
{
	const FFPASettings::FShown& Shown = FFPASettings::GetShown();
	TArray<FText> Sections;
	Sections.Add(LOCTEXT("ArmorDescIntro", "A powered body suit with its own energy cell. The cell slowly charges itself while worn."));

	// How to open the module screen, with the player's own keys.
	const FText Keys = Shown.ModuleKey.IsValid()
		? FText::Format(LOCTEXT("ArmorDescKey", "While wearing it, press {0} to open the module screen and install modules."), Shown.ModuleKey.GetDisplayName())
		: LOCTEXT("ArmorDescNoKey", "Modules are installed in the module screen, which has no key right now.");
	const FText ViewKey = Shown.ViewKey.IsValid()
		? FText::Format(LOCTEXT("ArmorDescViewKey", "Press {0} for third person."), Shown.ViewKey.GetDisplayName()) : FText::GetEmpty();
	Sections.Add(FText::Format(LOCTEXT("ArmorDescKeys", "{0}{1}{2}\nKeys: Options > Controls > Keybinds > FICSIT Exosuit."), Keys,
		FText::FromString(ViewKey.IsEmpty() ? TEXT("") : TEXT("\n")), ViewKey));

	Sections.Add(LOCTEXT("ArmorDescSlot", "Takes the Body slot, in place of the Hazmat Suit."));

	// Mod settings that are not at their defaults, as every number below and on the modules includes them.
	auto Percent = [](float Share) { return FText::AsNumber(FMath::RoundToInt(Share * 100.f)); };
	TArray<FText> Tuned;
	if (Shown.EnergyLevel > FFPASettings::MinLevel)
	{
		Tuned.Add(FText::Format(LOCTEXT("ArmorDescEnergy", "Energy difficulty {0}: modules use {1}% of the normal energy, charging is at {2}%"),
			FText::AsNumber(Shown.EnergyLevel), Percent(FFPASettings::EnergyUse(Shown.EnergyLevel)), Percent(FFPASettings::Charging(Shown.EnergyLevel))));
	}
	if (Shown.SpeedLevel > FFPASettings::MinLevel)
	{
		Tuned.Add(FText::Format(LOCTEXT("ArmorDescSpeed", "Speed reduction {0}: the suit adds {1}% of its normal extra speed"),
			FText::AsNumber(Shown.SpeedLevel), Percent(FFPASettings::SpeedShare(Shown.SpeedLevel))));
	}
	if (Tuned.Num() > 0)
	{
		Sections.Add(FText::Format(LOCTEXT("ArmorDescTuned", "Mod settings (included in all numbers):\n{0}"), FText::Join(FText::FromString(TEXT("\n")), Tuned)));
	}

	Sections.Add(Upgrades);
	mDescription = FText::Join(FText::FromString(TEXT("\n\n")), Sections);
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

void UFPAModuleDescriptor::SetNameAndDescription(const FText& Name, const FText& InFlavor)
{
	mDisplayName = Name;
	Flavor = InFlavor;
	// Read stats from this object: asking for the class defaults here would recurse while they are being built.
	const FText Stats = GetStatsTextFor(this);
	mDescription = FText::Format(LOCTEXT("ModuleDesc", "{0}\n\n{1}\n\nInstall it in the FICSIT Exosuit's module slots."), Flavor, Stats);
}

void UFPAModuleDescriptor::SetUpgradeText(const FText& Upgrades)
{
	const FText Stats = GetStatsTextFor(this, nullptr, false);
	mDescription = FText::Format(LOCTEXT("ModuleDescMk", "{0}\n\nMk.1:\n{1}\n\n{2}\n\nInstall it in the FICSIT Exosuit's module slots."), Flavor, Stats, Upgrades);
}

FText UFPAModuleDescriptor::GetStatsText(TSubclassOf<UFPAModuleDescriptor> Module)
{
	return GetStatsTextFor(Module ? Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr);
}

int32 UFPAModuleDescriptor::GetMkLevel(const UFPAModuleDescriptor* Defaults, const FFPAResearchEffect& Research)
{
	if (!Defaults)
	{
		return 1;
	}
	// Each MAM Mk adds the module's own strength again (or divides its energy use by one more), so the level is 1 + the
	// research bonus measured in Mk.1 modules.
	float Extra = 0.f;
	auto Share = [](float Added, float Base) { return Base > 0.f ? Added / Base : 0.f; };
	if (Defaults->CapacityBonus > 0.f) Extra = FMath::Max(Extra, Research.BatteryBoost);
	if (Defaults->RechargeBonus > 0.f) Extra = FMath::Max(Extra, Research.CapacitorBoost);
	if (Defaults->GeneratorRate > 0.f) Extra = FMath::Max(Extra, Research.GeneratorRateBoost);
	if (Defaults->SprintSpeedAdd > 0.f) Extra = FMath::Max(Extra, Share(Research.SprintSpeed, Defaults->SprintSpeedAdd));
	if (Defaults->JumpHeightBonus > 0.f) Extra = FMath::Max(Extra, Share(Research.JumpHeight, Defaults->JumpHeightBonus));
	if (Defaults->JetpackThrustBonus > 0.f)
	{
		Extra = FMath::Max(Extra, Share(Research.JetpackThrust, Defaults->JetpackThrustBonus));
		Extra = FMath::Max(Extra, FMath::Max(Research.JetpackFuelEfficiency, Research.JetpackRefill));
	}
	if (Defaults->FlightSpeed > 0.f)
	{
		Extra = FMath::Max(Extra, Share(Research.HoverSpeed, Defaults->FlightSpeed * 0.5f));
		Extra = FMath::Max(Extra, Research.HoverEfficiency);
	}
	if (Defaults->BoostSpeed > 0.f) Extra = FMath::Max(Extra, Share(Research.BoostSpeed, 1000.f));
	if (Defaults->bPreventsFallDamage) Extra = FMath::Max(Extra, Research.FallEfficiency);
	if (Defaults->DamageReduction > 0.f) Extra = FMath::Max(Extra, Share(Research.ArmorPerPlate, Defaults->DamageReduction));
	if (Defaults->bBlocksGas) Extra = FMath::Max(Extra, Research.GasEfficiency);
	if (Defaults->bBlocksRadiation) Extra = FMath::Max(Extra, Research.RadiationEfficiency);
	if (Defaults->ShieldEnergyPerDamage > 0.f) Extra = FMath::Max(Extra, Research.ShieldEfficiency);
	if (Defaults->RepairRate > 0.f) Extra = FMath::Max(Extra, Research.RepairRateBoost);
	return FMath::Clamp(1 + FMath::RoundToInt(Extra), 1, 5);
}

FText UFPAModuleDescriptor::GetStatsTextFor(const UFPAModuleDescriptor* Defaults, const FFPAResearchEffect* InResearch, bool bUpgradeNote)
{
	if (!Defaults)
	{
		return FText::GetEmpty();
	}

	// The module's numbers with MAM research applied the same way the suit applies it (FFPASuitStats). Without research
	// (item descriptions) these are the plain Mk.1 numbers. The mod's settings are always included.
	const FFPAResearchEffect NoResearch;
	const FFPAResearchEffect& R = InResearch ? *InResearch : NoResearch;
	const FFPASettings::FShown& Shown = FFPASettings::GetShown();
	const float Charging = FFPASettings::Charging(Shown.EnergyLevel);
	const float SpeedShare = FFPASettings::SpeedShare(Shown.SpeedLevel);
	const float General = (1.f - FMath::Clamp(R.EnergyCostReduction, 0.f, 0.9f)) * FFPASettings::EnergyUse(Shown.EnergyLevel);
	auto Efficient = [](float Efficiency) { return 1.f / (1.f + FMath::Max(Efficiency, 0.f)); };
	auto Upgraded = [](float Base, float Added) { return Base > 0.f ? Base + Added : Base; };

	const float Capacity = Defaults->CapacityBonus * (1.f + R.BatteryBoost);
	const float Recharge = Defaults->RechargeBonus * (1.f + R.CapacitorBoost) * Charging;
	const float PassiveDrain = Defaults->PassiveDrain * General;
	const float GeneratorRate = Defaults->GeneratorRate * (1.f + R.GeneratorRateBoost) * Charging;
	const float GeneratorShare = FFPAContent::GeneratorEfficiency + R.GeneratorEfficiency;
	const float SprintAdd = Upgraded(Defaults->SprintSpeedAdd, R.SprintSpeed) * SpeedShare;
	const float WalkAdd = Upgraded(Defaults->WalkSpeedAdd, R.WalkSpeed) * SpeedShare;
	const float SprintDrain = Defaults->DrainWhileSprinting * General;
	const float JumpBonus = Upgraded(Defaults->JumpHeightBonus, R.JumpHeight);
	const float JumpCost = Defaults->EnergyPerJump * General;
	const float JetThrust = Upgraded(Defaults->JetpackThrustBonus, R.JetpackThrust);
	const float JetDrain = Defaults->DrainWhileThrusting * General;
	const float FallCost = Defaults->EnergyPerFallMeter * General * Efficient(R.FallEfficiency);
	const float FlightSpeed = FFPASettings::FlightSpeed(Upgraded(Defaults->FlightSpeed, R.HoverSpeed), Shown.SpeedLevel);
	const float FlightDrain = Defaults->DrainWhileFlying * General * Efficient(R.HoverEfficiency);
	const float BoostSpeed = Upgraded(Defaults->BoostSpeed, R.BoostSpeed);
	const float BoostCost = Defaults->EnergyPerBoost * General;
	const float Armor = Upgraded(Defaults->DamageReduction, R.ArmorPerPlate);
	const float ArmorCap = FFPAContent::MaxDamageReduction + R.ArmorCap;
	const float GasDrain = Defaults->HazardDrain * General * Efficient(R.GasEfficiency);
	const float RadiationDrain = Defaults->HazardDrain * General * Efficient(R.RadiationEfficiency);
	const float ShieldCost = Defaults->ShieldEnergyPerDamage * General * Efficient(R.ShieldEfficiency);
	const float RepairRate = Defaults->RepairRate * (1.f + R.RepairRateBoost);
	const float RepairCost = Defaults->EnergyPerHealthRepaired * General;

	auto Number = [](float Value, int32 Decimals = 2)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = Decimals;
		return FText::AsNumber(Value, &Options);
	};

	TArray<FText> Lines;
	if (Capacity != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatCapacity", "{0} MJ capacity"), FormatSigned(Capacity, 0)));
		// Suit Power Cell research is a separate MAM line from Battery Cell Mk.2-5, but only works with a Battery Cell in.
		if (InResearch && R.BaseCapacity > 0.f)
		{
			Lines.Add(FText::Format(LOCTEXT("StatSuitCell", "While installed, your Suit Power Cell research adds {0} MJ to the suit's own cell"),
				FormatSigned(R.BaseCapacity, 0)));
		}
	}
	if (Recharge != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRecharge", "{0} MJ/s recharge"), FormatSigned(Recharge, 2)));
		// Likewise Suit Charger research needs a Capacitor installed.
		if (InResearch && R.BaseRecharge > 0.f)
		{
			Lines.Add(FText::Format(LOCTEXT("StatSuitCharger", "While installed, your Suit Charger research adds {0} MJ/s to the suit's built-in charger"),
				FormatSigned(R.BaseRecharge * Charging, 2)));
		}
	}
	if (PassiveDrain != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatDrain", "Uses {0} MJ/s"), Number(PassiveDrain)));
	}
	if (GeneratorRate > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatGenerator", "Charges up to {0} MJ/s by burning fuel from your inventory\n({1}% of their energy; pick the fuels, from Leaves to Ionized Fuel, in the module screen)"),
			Number(GeneratorRate, 1), FText::AsNumber(FMath::RoundToInt(GeneratorShare * 100.f))));
	}
	auto MetersPerSecond = [](float CmPerSecond) { return FText::AsNumber(FMath::RoundToInt(CmPerSecond / 10.f) / 10.f); };
	if (SprintAdd != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatSprint", "+{0} m/s sprint speed (a normal {1} m/s sprint becomes {2} m/s)"), MetersPerSecond(SprintAdd),
			MetersPerSecond(FFPAContent::BaseSprintSpeed), MetersPerSecond(FFPAContent::BaseSprintSpeed + SprintAdd)));
	}
	if (WalkAdd != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatWalk", "+{0} m/s walking speed (a normal {1} m/s walk becomes {2} m/s)"), MetersPerSecond(WalkAdd),
			MetersPerSecond(FFPAContent::BaseWalkSpeed), MetersPerSecond(FFPAContent::BaseWalkSpeed + WalkAdd)));
	}
	if (SprintDrain > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatSprintDrain", "Uses {0} MJ/s while sprinting"), Number(SprintDrain)));
	}
	if (JumpBonus != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatJump", "Jumps {0}x as high"), Number(1.f + JumpBonus)));
	}
	if (JumpCost > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatJumpCost", "Uses {0} MJ per jump"), Number(JumpCost)));
	}
	if (JetThrust > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatJetThrust", "Your Jetpack pushes {0}x as hard: it climbs, steers and flies sideways {0}x as fast"), Number(1.f + JetThrust)));
		Lines.Add(LOCTEXT("StatJetAirRefill", "Your Jetpack's tank also refills in mid-air while you aren't thrusting"));
		// Fuel and refill only change with FICSIT Jetpack research.
		if (R.JetpackFuelEfficiency > 0.f)
		{
			Lines.Add(FText::Format(LOCTEXT("StatJetFuel", "Your Jetpack burns {0}x the normal fuel"), Number(1.f / (1.f + R.JetpackFuelEfficiency))));
		}
		if (R.JetpackRefill > 0.f)
		{
			Lines.Add(FText::Format(LOCTEXT("StatJetRefill", "Your Jetpack's tank refills {0}x as fast"), Number(1.f + R.JetpackRefill)));
		}
	}
	if (JetDrain > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatJetDrain", "Uses {0} MJ/s while the Jetpack is thrusting"), Number(JetDrain)));
	}
	if (FlightSpeed > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatFlight", "Double-tap Jump to fly, and again to stop. Jump rises, Crouch sinks.\nFlies {0} m/s, {1} m/s sprinting"),
			MetersPerSecond(FlightSpeed * FFPAContent::FlightCruiseShare), MetersPerSecond(FlightSpeed)));
		Lines.Add(FText::Format(LOCTEXT("StatFlightDrain", "Uses {0} MJ/s while flying. Flight cuts out at {1}% energy, keeping some for the Fall Dampeners"),
			Number(FlightDrain), FText::AsNumber(FMath::RoundToInt(FFPAContent::FlightReserve * 100.f))));
		Lines.Add(FText::Format(LOCTEXT("StatFlightGrid", "Within {0} m of a powered power line, flying uses no suit energy"),
			FText::AsNumber(FMath::RoundToInt(FFPAContent::GridRange / 100.f))));
	}
	if (BoostSpeed > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatBoost", "Press the Boost Jets key (Left Alt unless changed) in the air to dash {0} m/s where you look, every {1} s.\nWhile flying or on the Hoverpack, that's on top of your speed"),
			MetersPerSecond(BoostSpeed), FText::AsNumber(FFPAContent::BoostCooldown)));
		Lines.Add(FText::Format(LOCTEXT("StatBoostCost", "Uses {0} MJ per dash"), Number(BoostCost)));
	}
	if (Defaults->bPreventsFallDamage)
	{
		Lines.Add(FText::Format(LOCTEXT("StatFall", "Blocks fall damage (uses {0} MJ per meter fallen)"), Number(FallCost)));
	}
	if (Armor != 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatArmor", "{0}% damage from attacks and hits (no energy needed; plates stack up to {1}%)"),
			FormatSigned(-Armor * 100.f, 0), FText::AsNumber(FMath::RoundToInt(ArmorCap * 100.f))));
	}
	if (Defaults->bBlocksGas)
	{
		Lines.Add(FText::Format(LOCTEXT("StatGas", "Blocks poison gas damage (uses {0}-{1} MJ/s while in gas)"),
			Number(GasDrain), Number(GasDrain * FFPAContent::HeavyExposureFactor)));
	}
	if (Defaults->bBlocksRadiation)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRadiation", "Blocks radiation damage (uses {0}-{1} MJ/s while exposed)"),
			Number(RadiationDrain), Number(RadiationDrain * FFPAContent::HeavyExposureFactor)));
	}
	if (ShieldCost > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatShield", "Absorbs damage from attacks and hits with suit energy ({0} MJ per point)"), Number(ShieldCost)));
	}
	if (RepairRate > 0.f)
	{
		Lines.Add(FText::Format(LOCTEXT("StatRepair", "Heals {0} health per second after {1} s without taking damage ({2} MJ per point; only while the suit is above {3}% energy)"),
			Number(RepairRate), FText::AsNumber(FFPAContent::RepairDelay), Number(RepairCost),
			FText::AsNumber(FMath::RoundToInt(FFPAContent::RepairReserve * 100.f))));
	}
	if (Defaults->DrainWhileSprinting > 0.f || Defaults->EnergyPerJump > 0.f || Defaults->DrainWhileThrusting > 0.f || Defaults->bPreventsFallDamage
		|| Defaults->FlightSpeed > 0.f || Defaults->BoostSpeed > 0.f
		|| Defaults->bBlocksGas || Defaults->bBlocksRadiation || Defaults->ShieldEnergyPerDamage > 0.f || Defaults->RepairRate > 0.f)
	{
		Lines.Add(LOCTEXT("StatNeedsPower", "Does nothing while the suit is out of energy"));
	}
	if (!InResearch)
	{
		if (bUpgradeNote)
		{
			Lines.Add(LOCTEXT("StatUpgrades", "Mk.2 to Mk.5 upgrades in the MAM (the FICSIT research trees) each add this module's strength again"));
		}
	}
	else
	{
		const int32 Mk = GetMkLevel(Defaults, R);
		Lines.Add(Mk >= 5 ? LOCTEXT("StatMkMax", "Fully upgraded (Mk.5)")
			: FText::Format(LOCTEXT("StatMkNext", "Numbers above are Mk.{0}, with your MAM research so far. Mk.{1} is next in the MAM."), FText::AsNumber(Mk), FText::AsNumber(Mk + 1)));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

UFPADesc_Module_BatteryCell::UFPADesc_Module_BatteryCell()
{
	CapacityBonus = 100.f;
	SetNameAndDescription(LOCTEXT("BatteryCellName", "Battery Cell Module"),
		LOCTEXT("BatteryCellFlavor", "An extra energy cell for the Exosuit."));
}

UFPADesc_Module_Capacitor::UFPADesc_Module_Capacitor()
{
	RechargeBonus = 0.75f;
	SetNameAndDescription(LOCTEXT("CapacitorName", "Capacitor Module"),
		LOCTEXT("CapacitorFlavor", "Speeds up the Exosuit's built-in charger."));
}

UFPADesc_Module_FuelGenerator::UFPADesc_Module_FuelGenerator()
{
	GeneratorRate = 2.f;
	SetNameAndDescription(LOCTEXT("FuelGeneratorName", "Fuel Generator Module"),
		LOCTEXT("FuelGeneratorFlavor", "A compact burner that keeps the Exosuit charged from the fuel you carry."));
}

UFPADesc_Module_SprintServos::UFPADesc_Module_SprintServos()
{
	SprintSpeedAdd = 1100.f;  // 9 -> 20 m/s; each MAM upgrade adds 10 m/s more
	WalkSpeedAdd = 500.f;     // 5 -> 10 m/s; each MAM upgrade adds 5 m/s more
	DrainWhileSprinting = 2.f;     // more than the base recharge plus one Capacitor (1.5 MJ/s), so sprinting shows on the bar
	SetNameAndDescription(LOCTEXT("SprintServosName", "Sprint Servos Module"),
		LOCTEXT("SprintServosFlavor", "Powered leg actuators that push your stride further."));
}

UFPADesc_Module_JumpBoosters::UFPADesc_Module_JumpBoosters()
{
	JumpHeightBonus = 1.f;    // twice as high; each MAM upgrade adds another normal jump
	EnergyPerJump = 0.75f;
	SetNameAndDescription(LOCTEXT("JumpBoostersName", "Jump Boosters Module"),
		LOCTEXT("JumpBoostersFlavor", "Short bursts from the suit's calf thrusters lift every jump."));
}

UFPADesc_Module_JetpackThrusters::UFPADesc_Module_JetpackThrusters()
{
	JetpackThrustBonus = 0.5f;  // 1.5x thrust; each MAM Mk adds another half. The FICSIT Jetpack tree also cuts fuel use and speeds up the refill.
	DrainWhileThrusting = 2.f;  // like sprinting: more than the base recharge, so flying shows on the bar
	SetNameAndDescription(LOCTEXT("JetpackThrustersName", "Jetpack Thrusters Module"),
		LOCTEXT("JetpackThrustersFlavor", "Feeds suit power into a worn Jetpack's burners. Needs a Jetpack in your Back slot."));
}

UFPADesc_Module_HoverThrusters::UFPADesc_Module_HoverThrusters()
{
	FlightSpeed = 3000.f;       // 30 m/s sprinting, 18 m/s otherwise; each MAM upgrade adds 10 m/s sprinting
	DrainWhileFlying = 6.f;     // a 200 MJ suit flies about half a minute before upgrades
	SetNameAndDescription(LOCTEXT("HoverThrustersName", "Hover Thrusters Module"),
		LOCTEXT("HoverThrustersFlavor", "Fans in the suit's back and legs, fed by the suit's cell. Real flight, no Jetpack or Hoverpack needed."));
}

UFPADesc_Module_BoostJets::UFPADesc_Module_BoostJets()
{
	BoostSpeed = 3000.f;        // 30 m/s dash; each MAM upgrade adds 10 m/s
	EnergyPerBoost = 8.f;
	SetNameAndDescription(LOCTEXT("BoostJetsName", "Boost Jets Module"),
		LOCTEXT("BoostJetsFlavor", "Rocket jets for a quick burst of speed in the air: dodge, cross a gap, or catch a ledge."));
}

UFPADesc_Module_FallDampeners::UFPADesc_Module_FallDampeners()
{
	bPreventsFallDamage = true;
	EnergyPerFallMeter = 1.f;      // per meter fallen: a 55 m drop costs about 55 MJ (the game caps fall damage, so height is the measure)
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
	HazardDrain = 5.f;  // MJ/s while in gas: 5 in a thin cloud, up to 7.5 in a thick one, before upgrades
	SetNameAndDescription(LOCTEXT("GasFilterName", "Gas Filter Module"),
		LOCTEXT("GasFilterFlavor", "A powered air scrubber that keeps poison gas out of the suit. Frees your Head slot from the Gas Mask."));
}

UFPADesc_Module_RadiationShielding::UFPADesc_Module_RadiationShielding()
{
	bBlocksRadiation = true;
	HazardDrain = 5.f;  // MJ/s while exposed: 5 near uranium, up to 7.5 in a hot zone, before upgrades
	SetNameAndDescription(LOCTEXT("RadiationShieldingName", "Radiation Shielding Module"),
		LOCTEXT("RadiationShieldingFlavor", "An iodine-infused lining with a powered field that turns away radiation."));
}

UFPADesc_Module_EnergyShield::UFPADesc_Module_EnergyShield()
{
	ShieldEnergyPerDamage = 2.5f;   // a fight (~7 damage/s) costs ~17 MJ/s before upgrades, ~9 at Mk.2
	SetNameAndDescription(LOCTEXT("EnergyShieldName", "Energy Shield Module"),
		LOCTEXT("EnergyShieldFlavor", "Projects a thin field around the suit that soaks up hits with stored energy."));
}

UFPADesc_Module_AutoRepair::UFPADesc_Module_AutoRepair()
{
	RepairRate = 1.f;
	EnergyPerHealthRepaired = 0.35f;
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
	mManufactoringDuration = 90.f;
}

UFPARecipe_Module_BatteryCell::UFPARecipe_Module_BatteryCell()
{
	SetProduct(UFPADesc_Module_BatteryCell::StaticClass());
	mManufactoringDuration = 40.f;
}

UFPARecipe_Module_Capacitor::UFPARecipe_Module_Capacitor()
{
	SetProduct(UFPADesc_Module_Capacitor::StaticClass());
	mManufactoringDuration = 40.f;
}

UFPARecipe_Module_FuelGenerator::UFPARecipe_Module_FuelGenerator()
{
	SetProduct(UFPADesc_Module_FuelGenerator::StaticClass());
	mManufactoringDuration = 50.f;
}

UFPARecipe_Module_SprintServos::UFPARecipe_Module_SprintServos()
{
	SetProduct(UFPADesc_Module_SprintServos::StaticClass());
	mManufactoringDuration = 45.f;
}

UFPARecipe_Module_JumpBoosters::UFPARecipe_Module_JumpBoosters()
{
	SetProduct(UFPADesc_Module_JumpBoosters::StaticClass());
	mManufactoringDuration = 45.f;
}

UFPARecipe_Module_JetpackThrusters::UFPARecipe_Module_JetpackThrusters()
{
	SetProduct(UFPADesc_Module_JetpackThrusters::StaticClass());
	mManufactoringDuration = 60.f;
}

UFPARecipe_Module_HoverThrusters::UFPARecipe_Module_HoverThrusters()
{
	SetProduct(UFPADesc_Module_HoverThrusters::StaticClass());
	mManufactoringDuration = 90.f;
}

UFPARecipe_Module_BoostJets::UFPARecipe_Module_BoostJets()
{
	SetProduct(UFPADesc_Module_BoostJets::StaticClass());
	mManufactoringDuration = 60.f;
}

UFPARecipe_Module_FallDampeners::UFPARecipe_Module_FallDampeners()
{
	SetProduct(UFPADesc_Module_FallDampeners::StaticClass());
	mManufactoringDuration = 45.f;
}

UFPARecipe_Module_ArmorPlating::UFPARecipe_Module_ArmorPlating()
{
	SetProduct(UFPADesc_Module_ArmorPlating::StaticClass());
	mManufactoringDuration = 50.f;
}

UFPARecipe_Module_GasFilter::UFPARecipe_Module_GasFilter()
{
	SetProduct(UFPADesc_Module_GasFilter::StaticClass());
	mManufactoringDuration = 50.f;
}

UFPARecipe_Module_RadiationShielding::UFPARecipe_Module_RadiationShielding()
{
	SetProduct(UFPADesc_Module_RadiationShielding::StaticClass());
	mManufactoringDuration = 60.f;
}

UFPARecipe_Module_EnergyShield::UFPARecipe_Module_EnergyShield()
{
	SetProduct(UFPADesc_Module_EnergyShield::StaticClass());
	mManufactoringDuration = 60.f;
}

UFPARecipe_Module_AutoRepair::UFPARecipe_Module_AutoRepair()
{
	SetProduct(UFPADesc_Module_AutoRepair::StaticClass());
	mManufactoringDuration = 50.f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Milestone

UFPASchematic_PowerArmor::UFPASchematic_PowerArmor()
{
	mType = ESchematicType::EST_Milestone;
	mDisplayName = LOCTEXT("SchematicName", "FICSIT Exosuit");
	mDescription = LOCTEXT("SchematicDesc", "Unlocks the FICSIT Exosuit (4 module slots) and eight of its modules at the Equipment Workshop. The Gas Filter, Auto-Repair, Jetpack Thrusters and Radiation Shielding modules follow by themselves once you can make Gas Filters, Medicinal Inhalers, the Jetpack and Iodine-Infused Filters.");
	mTechTier = 2;
	mTimeToComplete = 360.f;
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

void UFPASchematic_PowerArmor::SetDependencies(const TArray<UFGAvailabilityDependency*>& Dependencies)
{
	mSchematicDependencies.Reset();
	for (UFGAvailabilityDependency* Dependency : Dependencies)
	{
		mSchematicDependencies.Add(Dependency);
	}
	// Not shown or buyable in the HUB before its requirement is met (the Mk.2 milestone waits for the Tier 2 one).
	mHiddenUntilDependenciesMet = Dependencies.Num() > 0;
	mDependenciesBlocksSchematicAccess = Dependencies.Num() > 0;
}

UFPASchematic_PowerArmorMk2::UFPASchematic_PowerArmorMk2()
{
	mDisplayName = LOCTEXT("SchematicMk2Name", "FICSIT Exosuit Mk.2");
	mDescription = LOCTEXT("SchematicMk2Desc", "Opens up the rest of the Exosuit's frame: +8 module slots. Upgrades the suit you already have.");
	mTechTier = 5;
	mTimeToComplete = 600.f;
}

UFPASchematic_PowerArmorMk3::UFPASchematic_PowerArmorMk3()
{
	mDisplayName = LOCTEXT("SchematicMk3Name", "FICSIT Exosuit Mk.3");
	mDescription = LOCTEXT("SchematicMk3Desc", "Flight for the Exosuit: unlocks the Hover Thrusters and Boost Jets Modules at the Equipment Workshop and the FICSIT Flight research tree in the MAM, and adds 8 module slots. Upgrades the suit you already have, and turns it gold.");
	mTechTier = 7;
	mTimeToComplete = 900.f;
}

// ---------------------------------------------------------------------------------------------------------------------

const TArray<TSubclassOf<UFGItemDescriptor>>& FFPAContent::GetGeneratorFuels()
{
	return GeneratorFuels;
}

const TArray<TSubclassOf<UFGItemDescriptor>>& FFPAContent::GetDefaultGeneratorFuels()
{
	return DefaultGeneratorFuels;
}

const TArray<TSubclassOf<UDamageType>>& FFPAContent::GetGasDamageTypes()
{
	return GasDamageTypes;
}

TSubclassOf<UDamageType> FFPAContent::GetRadiationDamageType()
{
	return RadiationDamageType;
}

void FFPAContent::UnlockLateModules(AFGRecipeManager* Recipes, bool bAnnounce)
{
	static bool bBusy = false;  // adding a module recipe calls back in here through the same hook
	if (bBusy || !Recipes || !Recipes->HasAuthority() || !Recipes->IsRecipeAvailable(UFPARecipe_PowerArmor::StaticClass()))
	{
		return;
	}
	TGuardValue<bool> Guard(bBusy, true);

	struct FLateModule
	{
		TSubclassOf<UFGRecipe> Recipe;
		TSubclassOf<UFGItemDescriptor> Module;
		TArray<const TCHAR*> Needs;  // any one of these recipes
	};
	static TMap<FString, TSubclassOf<UFGRecipe>> Loaded;
	auto Find = [](const TCHAR* Path)
	{
		TSubclassOf<UFGRecipe>& Recipe = Loaded.FindOrAdd(FString(Path));
		if (!Recipe)
		{
			Recipe = LoadClass<UFGRecipe>(nullptr, Path);
			KeepAlive(Recipe);
		}
		return Recipe;
	};
	const FLateModule LateModules[] = {
		{ UFPARecipe_Module_GasFilter::StaticClass(), UFPADesc_Module_GasFilter::StaticClass(), { GasFilterRecipePath } },
		{ UFPARecipe_Module_AutoRepair::StaticClass(), UFPADesc_Module_AutoRepair::StaticClass(),
			{ InhalerRecipePaths[0], InhalerRecipePaths[1], InhalerRecipePaths[2], InhalerRecipePaths[3] } },
		{ UFPARecipe_Module_JetpackThrusters::StaticClass(), UFPADesc_Module_JetpackThrusters::StaticClass(), { JetpackRecipePath } },
		{ UFPARecipe_Module_RadiationShielding::StaticClass(), UFPADesc_Module_RadiationShielding::StaticClass(), { IodineFilterRecipePath } },
	};
	TArray<FString> Unlocked;
	for (const FLateModule& Late : LateModules)
	{
		if (Recipes->IsRecipeAvailable(Late.Recipe))
		{
			continue;
		}
		const bool bReady = Late.Needs.ContainsByPredicate([&](const TCHAR* Path)
		{
			const TSubclassOf<UFGRecipe> Needed = Find(Path);
			return Needed && Recipes->IsRecipeAvailable(Needed);
		});
		if (!bReady)
		{
			continue;
		}
		Recipes->AddAvailableRecipe(Late.Recipe);
		const FText Name = UFGItemDescriptor::GetItemName(Late.Module);
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Late module unlocked: %s"), *Name.ToString());
		Unlocked.Add(Name.ToString());
	}

	// One chat line for everything unlocked together: "the Gas Filter and Auto-Repair Modules can now be made...".
	AFGChatManager* Chat = bAnnounce && Unlocked.Num() > 0 ? AFGChatManager::Get(Recipes->GetWorld()) : nullptr;
	if (!Chat)
	{
		return;
	}
	FChatMessageStruct Message;
	Message.MessageType = EFGChatMessageType::CMT_SystemMessage;
	if (Unlocked.Num() == 1)
	{
		Message.MessageText = FText::Format(LOCTEXT("LateModuleUnlocked", "FICSIT Exosuit: the {0} can now be made at the Equipment Workshop."),
			FText::FromString(Unlocked[0]));
	}
	else
	{
		FString List;
		for (int32 Index = 0; Index < Unlocked.Num(); ++Index)
		{
			FString Short = Unlocked[Index];
			Short.RemoveFromEnd(TEXT(" Module"));
			List += Index == 0 ? TEXT("") : (Index == Unlocked.Num() - 1 ? TEXT(" and ") : TEXT(", "));
			List += Short;
		}
		Message.MessageText = FText::Format(LOCTEXT("LateModulesUnlocked", "FICSIT Exosuit: the {0} Modules can now be made at the Equipment Workshop."),
			FText::FromString(List));
	}
	Chat->BroadcastChatMessage(Message);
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

	// Icons: base-game icons recolored at startup (see FPAIcons.cpp). Each texture is both the small and the big icon.
	FFPAIcons::Generate();
	auto SetIcon = [](auto* Descriptor, const TCHAR* Key)
	{
		UTexture2D* Texture = FFPAIcons::Get(Key);
		Descriptor->SetIcons(Texture, Texture);
	};
	SetIcon(GetMutableDefault<UFPADesc_PowerArmor>(), FFPAIcons::Suit);
	SetIcon(GetMutableDefault<UFPADesc_Module_BatteryCell>(), FFPAIcons::BatteryCell);
	SetIcon(GetMutableDefault<UFPADesc_Module_Capacitor>(), FFPAIcons::Capacitor);
	SetIcon(GetMutableDefault<UFPADesc_Module_FuelGenerator>(), FFPAIcons::FuelGenerator);
	SetIcon(GetMutableDefault<UFPADesc_Module_SprintServos>(), FFPAIcons::SprintServos);
	SetIcon(GetMutableDefault<UFPADesc_Module_JumpBoosters>(), FFPAIcons::JumpBoosters);
	SetIcon(GetMutableDefault<UFPADesc_Module_JetpackThrusters>(), FFPAIcons::JetpackThrusters);
	SetIcon(GetMutableDefault<UFPADesc_Module_FallDampeners>(), FFPAIcons::FallDampeners);
	SetIcon(GetMutableDefault<UFPADesc_Module_ArmorPlating>(), FFPAIcons::ArmorPlating);
	SetIcon(GetMutableDefault<UFPADesc_Module_GasFilter>(), FFPAIcons::GasFilter);
	SetIcon(GetMutableDefault<UFPADesc_Module_RadiationShielding>(), FFPAIcons::RadiationShielding);
	SetIcon(GetMutableDefault<UFPADesc_Module_EnergyShield>(), FFPAIcons::EnergyShield);
	SetIcon(GetMutableDefault<UFPADesc_Module_AutoRepair>(), FFPAIcons::AutoRepair);
	SetIcon(GetMutableDefault<UFPADesc_Module_HoverThrusters>(), FFPAIcons::HoverThrusters);
	SetIcon(GetMutableDefault<UFPADesc_Module_BoostJets>(), FFPAIcons::BoostJets);

	const TSubclassOf<UFGItemDescriptor> Screw = LoadItem(ScrewPath);

	// Fuel Generator fuels (see GeneratorFuelPaths).
	GeneratorFuels.Reset();
	DefaultGeneratorFuels.Reset();
	for (const FFuelPath& FuelPath : GeneratorFuelPaths)
	{
		if (const TSubclassOf<UFGItemDescriptor> Fuel = LoadItem(FuelPath.Path))
		{
			GeneratorFuels.Add(Fuel);
			if (FuelPath.bOnByDefault)
			{
				DefaultGeneratorFuels.Add(Fuel);
			}
		}
	}

	// Costs: a bit above the game's own equipment of the same tier (the suit is the big one). Core modules use only
	// Tier 2 parts, as they unlock with the Tier 2 milestone; the four late modules use parts from when they unlock.
	const TSubclassOf<UFGItemDescriptor> ModularFrame = LoadItem(ModularFramePath);
	const TSubclassOf<UFGItemDescriptor> CopperSheet = LoadItem(CopperSheetPath);
	GetMutableDefault<UFPARecipe_PowerArmor>()->SetIngredients({
		FItemAmount(ModularFrame, 5),
		FItemAmount(ReinforcedPlate, 15),
		FItemAmount(Rotor, 10),
		FItemAmount(Cable, 60),
	});
	GetMutableDefault<UFPARecipe_Module_BatteryCell>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 4),
		FItemAmount(CopperSheet, 20),
		FItemAmount(Wire, 60),
	});
	GetMutableDefault<UFPARecipe_Module_Capacitor>()->SetIngredients({
		FItemAmount(ModularFrame, 2),
		FItemAmount(CopperSheet, 30),
		FItemAmount(Cable, 50),
	});
	GetMutableDefault<UFPARecipe_Module_FuelGenerator>()->SetIngredients({
		FItemAmount(ModularFrame, 3),
		FItemAmount(Rotor, 6),
		FItemAmount(CopperSheet, 25),
	});
	GetMutableDefault<UFPARecipe_Module_SprintServos>()->SetIngredients({
		FItemAmount(ReinforcedPlate, 6),
		FItemAmount(Rotor, 8),
		FItemAmount(Screw, 150),
	});
	GetMutableDefault<UFPARecipe_Module_JumpBoosters>()->SetIngredients({
		FItemAmount(ModularFrame, 2),
		FItemAmount(Rotor, 6),
		FItemAmount(Cable, 40),
	});
	GetMutableDefault<UFPARecipe_Module_FallDampeners>()->SetIngredients({
		FItemAmount(ModularFrame, 2),
		FItemAmount(ReinforcedPlate, 8),
		FItemAmount(Screw, 200),
	});
	GetMutableDefault<UFPARecipe_Module_ArmorPlating>()->SetIngredients({
		FItemAmount(ModularFrame, 4),
		FItemAmount(ReinforcedPlate, 20),
		FItemAmount(Screw, 250),
	});
	GetMutableDefault<UFPARecipe_Module_EnergyShield>()->SetIngredients({
		FItemAmount(ModularFrame, 4),
		FItemAmount(Rotor, 10),
		FItemAmount(CopperSheet, 40),
		FItemAmount(Cable, 100),
	});

	// Late modules.
	GetMutableDefault<UFPARecipe_Module_GasFilter>()->SetIngredients({
		FItemAmount(LoadItem(FilterPath), 10),
		FItemAmount(LoadItem(FabricPath), 40),
		FItemAmount(LoadItem(SteelPipePath), 10),
	});
	GetMutableDefault<UFPARecipe_Module_AutoRepair>()->SetIngredients({
		FItemAmount(LoadItem(InhalerPath), 10),
		FItemAmount(ModularFrame, 3),
		FItemAmount(Wire, 60),
	});
	GetMutableDefault<UFPARecipe_Module_JetpackThrusters>()->SetIngredients({
		FItemAmount(LoadItem(MotorPath), 5),
		FItemAmount(LoadItem(EncasedBeamPath), 5),
		FItemAmount(Wire, 100),
	});
	GetMutableDefault<UFPARecipe_Module_RadiationShielding>()->SetIngredients({
		FItemAmount(LoadItem(IodineFilterPath), 10),
		FItemAmount(LoadItem(AlcladPath), 30),
		FItemAmount(LoadItem(RubberPath), 30),
	});

	// Flight modules (Tier 7 Mk.3 milestone): a little above the Hoverpack's own recipe.
	GetMutableDefault<UFPARecipe_Module_HoverThrusters>()->SetIngredients({
		FItemAmount(LoadItem(MotorPath), 10),
		FItemAmount(LoadItem(AlcladPath), 50),
		FItemAmount(LoadItem(ComputerPath), 10),
		FItemAmount(LoadItem(HeavyFramePath), 5),
	});
	GetMutableDefault<UFPARecipe_Module_BoostJets>()->SetIngredients({
		FItemAmount(LoadItem(AluminumCasingPath), 40),
		FItemAmount(LoadItem(MotorPath), 6),
		FItemAmount(LoadItem(QuickwirePath), 200),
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
	// Priced near the game's Tier 3 milestones (it is a Tier 2 milestone, but a big step up for the pioneer).
	Schematic->SetCostAndIcon({
		FItemAmount(ModularFrame, 20),
		FItemAmount(ReinforcedPlate, 100),
		FItemAmount(Rotor, 100),
		FItemAmount(Cable, 400),
	}, FFPAIcons::Get(FFPAIcons::Suit));

	// The game's own recipe-unlock Blueprint carries the HUB reward display, so use it rather than a bare C++ unlock.
	UClass* UnlockClass = LoadClass<UFGUnlockRecipe>(nullptr, UnlockRecipePath);
	KeepAlive(UnlockClass);
	auto MakeRecipeUnlock = [UnlockClass](UObject* Owner, const TCHAR* Name, const TArray<TSubclassOf<UFGRecipe>>& Recipes) -> UFGUnlock*
	{
		if (!UnlockClass)
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("Missing %s; %s will unlock no recipes"), UnlockRecipePath, *Owner->GetClass()->GetName());
			return nullptr;
		}
		UFGUnlockRecipe* Unlock = NewObject<UFGUnlockRecipe>(Owner, UnlockClass, Name);
		KeepAlive(Unlock);
		// The recipe list is protected and its setter is editor-only, so set it through reflection (works in shipping).
		if (FProperty* RecipesProp = UFGUnlockRecipe::StaticClass()->FindPropertyByName(TEXT("mRecipes")))
		{
			*RecipesProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGRecipe>>>(Unlock) = Recipes;
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("UFGUnlockRecipe::mRecipes not found; %s will unlock no recipes"), *Owner->GetClass()->GetName());
		}
		return Unlock;
	};
	if (UFGUnlock* Unlock = MakeRecipeUnlock(Schematic, TEXT("UnlockPowerArmorRecipe"), {
			UFPARecipe_PowerArmor::StaticClass(),
			UFPARecipe_Module_BatteryCell::StaticClass(),
			UFPARecipe_Module_Capacitor::StaticClass(),
			UFPARecipe_Module_FuelGenerator::StaticClass(),
			UFPARecipe_Module_SprintServos::StaticClass(),
			UFPARecipe_Module_JumpBoosters::StaticClass(),
			UFPARecipe_Module_FallDampeners::StaticClass(),
			UFPARecipe_Module_ArmorPlating::StaticClass(),
			UFPARecipe_Module_EnergyShield::StaticClass(),
		}))
	{
		Schematic->SetUnlocks({ Unlock });
	}

	// MAM research: speed upgrades for the suit, in their own tree that opens with the Power Armor milestone.
	UClass* InfoOnlyUnlock = LoadClass<UFGUnlock>(nullptr, TEXT("/Game/FactoryGame/Unlocks/BP_UnlockInfoOnly.BP_UnlockInfoOnly_C"));
	KeepAlive(InfoOnlyUnlock);
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		Research->GetDefaultObject<UFPAResearchSchematic>()->Setup(InfoOnlyUnlock);
	}
	// Item descriptions list each module's numbers at every Mk (needs the research table).
	RefreshDescriptions();
	UClass* ResearchNodeClass = LoadClass<UFGResearchTreeNode>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C"));
	KeepAlive(ResearchNodeClass);
	for (const TSubclassOf<UFPAResearchTreeBase>& Tree : UFPAResearchTreeBase::GetAll())
	{
		UFPAResearchTreeBase* TreeDefaults = Tree->GetDefaultObject<UFPAResearchTreeBase>();
		// The Flight tree waits for the Tier 7 Mk.3 milestone; the rest open with the suit itself.
		const TSubclassOf<UFGSchematic> OpenedBy = TreeDefaults->Category == EFPAResearchTree::Flight
			? TSubclassOf<UFGSchematic>(UFPASchematic_PowerArmorMk3::StaticClass()) : TSubclassOf<UFGSchematic>(UFPASchematic_PowerArmor::StaticClass());
		TreeDefaults->BuildNodes(ResearchNodeClass, OpenedBy);
	}

	// An info-only HUB reward card (its text shows on the milestone).
	auto MakeInfoUnlock = [InfoOnlyUnlock](UObject* Owner, const TCHAR* Name, const FText& Title, const FText& Description, UTexture2D* Icon) -> UFGUnlock*
	{
		if (!InfoOnlyUnlock)
		{
			return nullptr;
		}
		UFGUnlock* Info = NewObject<UFGUnlock>(Owner, InfoOnlyUnlock, Name);
		KeepAlive(Info);
		auto SetInfo = [Info](const TCHAR* Field, auto Value)
		{
			if (FProperty* Prop = Info->GetClass()->FindPropertyByName(Field))
			{
				*Prop->ContainerPtrToValuePtr<decltype(Value)>(Info) = Value;
			}
		};
		SetInfo(TEXT("mUnlockName"), Title);
		SetInfo(TEXT("mUnlockDescription"), Description);
		SetInfo(TEXT("mUnlockIconBig"), TObjectPtr<UTexture2D>(Icon));
		SetInfo(TEXT("mUnlockIconSmall"), TObjectPtr<UTexture2D>(Icon));
		return Info;
	};

	// Tier 5 milestone: no recipe, just more slots for the suit (counted in FFPAResearchEffect::GetPurchased).
	UFPASchematic_PowerArmorMk2* Mk2 = GetMutableDefault<UFPASchematic_PowerArmorMk2>();
	Mk2->SetCostAndIcon({
		FItemAmount(LoadItem(MotorPath), 150),
		FItemAmount(LoadItem(EncasedBeamPath), 100),
		FItemAmount(LoadItem(PlasticPath), 300),
		FItemAmount(LoadItem(RubberPath), 300),
	}, FFPAIcons::Get(FFPAIcons::SuitMk2));
	if (UFGUnlock* Info = MakeInfoUnlock(Mk2, TEXT("UnlockPowerArmorMk2"), LOCTEXT("Mk2UnlockName", "Exosuit: +8 module slots"),
		LOCTEXT("Mk2UnlockDesc", "Your FICSIT Exosuit gets 8 more module slots: enough for one of every module, with Module Racks adding more."),
		FFPAIcons::Get(FFPAIcons::SuitMk2)))
	{
		Mk2->SetUnlocks({ Info });
	}
	UFPASchematicPurchasedDependency* NeedsMk1 = NewObject<UFPASchematicPurchasedDependency>(Mk2);
	KeepAlive(NeedsMk1);
	NeedsMk1->SetSchematics({ UFPASchematic_PowerArmor::StaticClass() });
	Mk2->SetDependencies({ NeedsMk1 });

	// Tier 7 milestone: flight. The two flight modules' recipes, 8 more slots, and the FICSIT Flight tree (opened above).
	// Priced like the game's Tier 7 milestones.
	UFPASchematic_PowerArmorMk3* Mk3 = GetMutableDefault<UFPASchematic_PowerArmorMk3>();
	Mk3->SetCostAndIcon({
		FItemAmount(LoadItem(AlcladPath), 300),
		FItemAmount(LoadItem(AluminumCasingPath), 400),
		FItemAmount(LoadItem(ComputerPath), 150),
		FItemAmount(LoadItem(HeavyFramePath), 100),
	}, FFPAIcons::Get(FFPAIcons::SuitMk3));
	TArray<UFGUnlock*> Mk3Unlocks;
	if (UFGUnlock* Recipes = MakeRecipeUnlock(Mk3, TEXT("UnlockPowerArmorMk3Recipes"),
		{ UFPARecipe_Module_HoverThrusters::StaticClass(), UFPARecipe_Module_BoostJets::StaticClass() }))
	{
		Mk3Unlocks.Add(Recipes);
	}
	if (UFGUnlock* Info = MakeInfoUnlock(Mk3, TEXT("UnlockPowerArmorMk3"), LOCTEXT("Mk3UnlockName", "Exosuit: +8 module slots"),
		LOCTEXT("Mk3UnlockDesc", "Your FICSIT Exosuit gets 8 more module slots (a second full row with all four Module Racks), and turns gold."),
		FFPAIcons::Get(FFPAIcons::SuitMk3)))
	{
		Mk3Unlocks.Add(Info);
	}
	Mk3->SetUnlocks(Mk3Unlocks);
	UFPASchematicPurchasedDependency* NeedsMk2 = NewObject<UFPASchematicPurchasedDependency>(Mk3);
	KeepAlive(NeedsMk2);
	NeedsMk2->SetSchematics({ UFPASchematic_PowerArmorMk2::StaticClass() });
	Mk3->SetDependencies({ NeedsMk2 });

	UE_LOG(LogFicsitPowerArmor, Log, TEXT("FICSIT Exosuit content initialized"));
}


// ---------------------------------------------------------------------------------------------------------------------
// Numbers by Mk, for item descriptions and the MAM reward cards

namespace
{
	/** One number a module (or the suit) has, as shown to the player: "Top sprint speed 30 m/s". */
	struct FStatValue
	{
		FText Label;
		float Value = 0.f;
		float High = -1.f;   // for a range ("5-7.5"), else negative
		const TCHAR* Unit = TEXT("");
		int32 Decimals = 0;
	};

	FText FormatValue(float Value, int32 Decimals)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = Decimals;
		return FText::AsNumber(Value, &Options);
	}

	FText FormatStat(const FStatValue& Stat, bool bWithUnit)
	{
		FText Number = FormatValue(Stat.Value, Stat.Decimals);
		if (Stat.High >= 0.f)
		{
			Number = FText::Format(LOCTEXT("StatRange", "{0}-{1}"), Number, FormatValue(Stat.High, Stat.Decimals));
		}
		return bWithUnit ? FText::Format(LOCTEXT("StatWithUnit", "{0}{1}"), Number, FText::FromString(Stat.Unit)) : Number;
	}

	/**
	 * The module's numbers with this research (the same math as AFPAPowerArmor::GetStats). With no module, the suit's
	 * own: its cell and charger (with the module they need installed), energy use and extra slots.
	 */
	TArray<FStatValue> ListStats(const UFPAModuleDescriptor* D, const FFPAResearchEffect& R)
	{
		TArray<FStatValue> Stats;
		const FFPASettings::FShown& Shown = FFPASettings::GetShown();
		const float Charging = FFPASettings::Charging(Shown.EnergyLevel);
		const float SpeedShare = FFPASettings::SpeedShare(Shown.SpeedLevel);
		const float General = (1.f - FMath::Clamp(R.EnergyCostReduction, 0.f, 0.9f)) * FFPASettings::EnergyUse(Shown.EnergyLevel);
		auto Efficient = [](float Efficiency) { return 1.f / (1.f + FMath::Max(Efficiency, 0.f)); };
		auto Add = [&Stats](const FText& Label, float Value, const TCHAR* Unit, int32 Decimals, float High = -1.f)
		{
			FStatValue& Stat = Stats.AddDefaulted_GetRef();
			Stat.Label = Label;
			Stat.Value = Value;
			Stat.High = High;
			Stat.Unit = Unit;
			Stat.Decimals = Decimals;
		};
		const TCHAR* MJ = TEXT(" MJ");
		const TCHAR* MJs = TEXT(" MJ/s");
		const TCHAR* Ms = TEXT(" m/s");
		const TCHAR* Pct = TEXT("%");
		const TCHAR* Times = TEXT("x");

		if (!D)
		{
			const AFPAPowerArmor* Suit = GetDefault<AFPAPowerArmor>();
			Add(LOCTEXT("LsSuitCell", "Suit's own cell (with a Battery Cell installed)"), Suit->BaseMaxEnergy + R.BaseCapacity, MJ, 0);
			Add(LOCTEXT("LsSuitCharger", "Built-in charger (with a Capacitor installed)"), (Suit->BaseRechargeRate + R.BaseRecharge) * Charging, MJs, 2);
			Add(LOCTEXT("LsEnergyUse", "Energy every module uses"), General * 100.f, Pct, 0);
			Add(LOCTEXT("LsSlots", "Extra module slots from Module Racks"), (float)R.ExtraSlots, TEXT(""), 0);
			return Stats;
		}
		if (D->CapacityBonus > 0.f)
		{
			Add(LOCTEXT("LsCapacity", "Capacity"), D->CapacityBonus * (1.f + R.BatteryBoost), MJ, 0);
		}
		if (D->RechargeBonus > 0.f)
		{
			Add(LOCTEXT("LsRecharge", "Recharge"), D->RechargeBonus * (1.f + R.CapacitorBoost) * Charging, MJs, 2);
		}
		if (D->GeneratorRate > 0.f)
		{
			Add(LOCTEXT("LsGenRate", "Charge rate"), D->GeneratorRate * (1.f + R.GeneratorRateBoost) * Charging, MJs, 1);
			Add(LOCTEXT("LsGenShare", "Fuel energy kept"), (FFPAContent::GeneratorEfficiency + R.GeneratorEfficiency) * 100.f, Pct, 0);
		}
		if (D->SprintSpeedAdd > 0.f)
		{
			Add(LOCTEXT("LsSprint", "Top sprint speed"), (FFPAContent::BaseSprintSpeed + (D->SprintSpeedAdd + R.SprintSpeed) * SpeedShare) / 100.f, Ms, 1);
		}
		if (D->WalkSpeedAdd > 0.f)
		{
			Add(LOCTEXT("LsWalk", "Top walking speed"), (FFPAContent::BaseWalkSpeed + (D->WalkSpeedAdd + R.WalkSpeed) * SpeedShare) / 100.f, Ms, 1);
		}
		if (D->DrainWhileSprinting > 0.f)
		{
			Add(LOCTEXT("LsSprintDrain", "Energy while sprinting"), D->DrainWhileSprinting * General, MJs, 2);
		}
		if (D->JumpHeightBonus > 0.f)
		{
			Add(LOCTEXT("LsJump", "Jump height"), 1.f + D->JumpHeightBonus + R.JumpHeight, Times, 1);
		}
		if (D->EnergyPerJump > 0.f)
		{
			Add(LOCTEXT("LsJumpCost", "Energy per jump"), D->EnergyPerJump * General, MJ, 2);
		}
		if (D->JetpackThrustBonus > 0.f)
		{
			Add(LOCTEXT("LsJetThrust", "Jetpack thrust"), 1.f + D->JetpackThrustBonus + R.JetpackThrust, Times, 1);
			Add(LOCTEXT("LsJetFuel", "Jetpack fuel use"), Efficient(R.JetpackFuelEfficiency), Times, 2);
			Add(LOCTEXT("LsJetRefill", "Jetpack refill speed"), 1.f + FMath::Max(R.JetpackRefill, 0.f), Times, 1);
		}
		if (D->DrainWhileThrusting > 0.f)
		{
			Add(LOCTEXT("LsJetDrain", "Energy while thrusting"), D->DrainWhileThrusting * General, MJs, 2);
		}
		if (D->FlightSpeed > 0.f)
		{
			const float Top = FFPASettings::FlightSpeed(D->FlightSpeed + R.HoverSpeed, Shown.SpeedLevel);
			Add(LOCTEXT("LsFlySprint", "Flying speed, sprinting"), Top / 100.f, Ms, 1);
			Add(LOCTEXT("LsFly", "Flying speed"), Top * FFPAContent::FlightCruiseShare / 100.f, Ms, 1);
			Add(LOCTEXT("LsFlyDrain", "Energy while flying"), D->DrainWhileFlying * General * Efficient(R.HoverEfficiency), MJs, 2);
		}
		if (D->BoostSpeed > 0.f)
		{
			Add(LOCTEXT("LsBoost", "Dash speed"), (D->BoostSpeed + R.BoostSpeed) / 100.f, Ms, 1);
			Add(LOCTEXT("LsBoostCost", "Energy per dash"), D->EnergyPerBoost * General, MJ, 2);
		}
		if (D->bPreventsFallDamage)
		{
			Add(LOCTEXT("LsFall", "Energy per meter fallen"), D->EnergyPerFallMeter * General * Efficient(R.FallEfficiency), MJ, 2);
		}
		if (D->DamageReduction > 0.f)
		{
			Add(LOCTEXT("LsArmor", "Damage taken off per plate"), (D->DamageReduction + R.ArmorPerPlate) * 100.f, Pct, 0);
			Add(LOCTEXT("LsArmorCap", "Most all plates can take off"), (FFPAContent::MaxDamageReduction + R.ArmorCap) * 100.f, Pct, 0);
		}
		if (D->bBlocksGas)
		{
			const float Drain = D->HazardDrain * General * Efficient(R.GasEfficiency);
			Add(LOCTEXT("LsGas", "Energy while in gas"), Drain, MJs, 2, Drain * FFPAContent::HeavyExposureFactor);
		}
		if (D->bBlocksRadiation)
		{
			const float Drain = D->HazardDrain * General * Efficient(R.RadiationEfficiency);
			Add(LOCTEXT("LsRadiation", "Energy while exposed to radiation"), Drain, MJs, 2, Drain * FFPAContent::HeavyExposureFactor);
		}
		if (D->ShieldEnergyPerDamage > 0.f)
		{
			Add(LOCTEXT("LsShield", "Energy per point of damage absorbed"), D->ShieldEnergyPerDamage * General * Efficient(R.ShieldEfficiency), MJ, 2);
		}
		if (D->RepairRate > 0.f)
		{
			Add(LOCTEXT("LsRepair", "Healing"), D->RepairRate * (1.f + R.RepairRateBoost), TEXT(" HP/s"), 1);
			Add(LOCTEXT("LsRepairCost", "Energy per point healed"), D->EnergyPerHealthRepaired * General, MJ, 2);
		}
		return Stats;
	}

	/** The item whose numbers a research line changes (null: the suit's own numbers), and the recipe card it shows. */
	struct FLineInfo
	{
		const TCHAR* Line;
		UClass* Module;
		UClass* Recipe;
	};

	const TArray<FLineInfo>& GetLineInfos()
	{
		static const TArray<FLineInfo> Lines = {
			{ FFPAIcons::SuitCell, nullptr, UFPARecipe_Module_BatteryCell::StaticClass() },
			{ FFPAIcons::SuitCharger, nullptr, UFPARecipe_Module_Capacitor::StaticClass() },
			{ FFPAIcons::ModuleRack, nullptr, UFPARecipe_PowerArmor::StaticClass() },
			{ FFPAIcons::PowerManagement, nullptr, UFPARecipe_PowerArmor::StaticClass() },
			{ FFPAIcons::BatteryCell, UFPADesc_Module_BatteryCell::StaticClass(), UFPARecipe_Module_BatteryCell::StaticClass() },
			{ FFPAIcons::Capacitor, UFPADesc_Module_Capacitor::StaticClass(), UFPARecipe_Module_Capacitor::StaticClass() },
			{ FFPAIcons::FuelGenerator, UFPADesc_Module_FuelGenerator::StaticClass(), UFPARecipe_Module_FuelGenerator::StaticClass() },
			{ FFPAIcons::SprintServos, UFPADesc_Module_SprintServos::StaticClass(), UFPARecipe_Module_SprintServos::StaticClass() },
			{ FFPAContent::WalkLine, UFPADesc_Module_SprintServos::StaticClass(), UFPARecipe_Module_SprintServos::StaticClass() },
			{ FFPAIcons::JumpBoosters, UFPADesc_Module_JumpBoosters::StaticClass(), UFPARecipe_Module_JumpBoosters::StaticClass() },
			{ FFPAIcons::JetpackThrusters, UFPADesc_Module_JetpackThrusters::StaticClass(), UFPARecipe_Module_JetpackThrusters::StaticClass() },
			{ FFPAIcons::JetpackFuel, UFPADesc_Module_JetpackThrusters::StaticClass(), UFPARecipe_Module_JetpackThrusters::StaticClass() },
			{ FFPAIcons::JetpackRefill, UFPADesc_Module_JetpackThrusters::StaticClass(), UFPARecipe_Module_JetpackThrusters::StaticClass() },
			{ FFPAIcons::HoverThrusters, UFPADesc_Module_HoverThrusters::StaticClass(), UFPARecipe_Module_HoverThrusters::StaticClass() },
			{ FFPAIcons::HoverEfficiency, UFPADesc_Module_HoverThrusters::StaticClass(), UFPARecipe_Module_HoverThrusters::StaticClass() },
			{ FFPAIcons::BoostJets, UFPADesc_Module_BoostJets::StaticClass(), UFPARecipe_Module_BoostJets::StaticClass() },
			{ FFPAIcons::FallDampeners, UFPADesc_Module_FallDampeners::StaticClass(), UFPARecipe_Module_FallDampeners::StaticClass() },
			{ FFPAIcons::ArmorPlating, UFPADesc_Module_ArmorPlating::StaticClass(), UFPARecipe_Module_ArmorPlating::StaticClass() },
			{ FFPAIcons::EnergyShield, UFPADesc_Module_EnergyShield::StaticClass(), UFPARecipe_Module_EnergyShield::StaticClass() },
			{ FFPAIcons::AutoRepair, UFPADesc_Module_AutoRepair::StaticClass(), UFPARecipe_Module_AutoRepair::StaticClass() },
			{ FFPAIcons::GasFilter, UFPADesc_Module_GasFilter::StaticClass(), UFPARecipe_Module_GasFilter::StaticClass() },
			{ FFPAIcons::RadiationShielding, UFPADesc_Module_RadiationShielding::StaticClass(), UFPARecipe_Module_RadiationShielding::StaticClass() },
		};
		return Lines;
	}

	const FLineInfo* FindLine(const TCHAR* Line)
	{
		return GetLineInfos().FindByPredicate([Line](const FLineInfo& Info) { return FCString::Strcmp(Info.Line, Line) == 0; });
	}

	const UFPAModuleDescriptor* LineModule(const FLineInfo& Info)
	{
		return Info.Module ? Info.Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr;
	}

	/** "Top sprint speed: 20 → 30 → 40 → 50 → 60 m/s", one line per number the line's research changes. */
	TArray<FText> LadderLines(const TCHAR* Line)
	{
		TArray<FText> Lines;
		const FLineInfo* Info = FindLine(Line);
		if (!Info)
		{
			return Lines;
		}
		const UFPAModuleDescriptor* Module = LineModule(*Info);
		TArray<TArray<FStatValue>> ByMk;
		FFPAResearchEffect Research;
		ByMk.Add(ListStats(Module, Research));
		for (const FFPAResearchEffect& Step : UFPAResearchSchematic::GetLineSteps(Line))
		{
			Research.Add(Step);
			ByMk.Add(ListStats(Module, Research));
		}
		const FText Arrow = FText::FromString(TEXT(" \x2192 "));
		for (int32 Stat = 0; Stat < ByMk[0].Num(); ++Stat)
		{
			TArray<FText> Values;
			bool bChanges = false;
			for (const TArray<FStatValue>& Mk : ByMk)
			{
				Values.Add(FormatStat(Mk[Stat], false));
				bChanges |= !FMath::IsNearlyEqual(Mk[Stat].Value, ByMk[0][Stat].Value);
			}
			if (bChanges)
			{
				Lines.Add(FText::Format(LOCTEXT("LadderLine", "{0}: {1}{2}"), ByMk[0][Stat].Label, FText::Join(Arrow, Values),
					FText::FromString(ByMk[0][Stat].Unit)));
			}
		}
		return Lines;
	}
}

TSubclassOf<UFGRecipe> FFPAContent::GetLineRecipe(const TCHAR* Line)
{
	const FLineInfo* Info = FindLine(Line);
	return Info ? Info->Recipe : nullptr;
}

FText FFPAContent::GetUpgradeSummary(const TCHAR* Line, const FFPAResearchEffect& Before, const FFPAResearchEffect& After)
{
	const FLineInfo* Info = FindLine(Line);
	if (!Info)
	{
		return FText::GetEmpty();
	}
	const UFPAModuleDescriptor* Module = LineModule(*Info);
	const TArray<FStatValue> From = ListStats(Module, Before);
	const TArray<FStatValue> To = ListStats(Module, After);
	TArray<FText> Changes;
	for (int32 Stat = 0; Stat < From.Num() && Stat < To.Num(); ++Stat)
	{
		if (!FMath::IsNearlyEqual(From[Stat].Value, To[Stat].Value))
		{
			Changes.Add(FText::Format(LOCTEXT("UpgradeChange", "{0}: {1} \x2192 {2}"), From[Stat].Label, FormatStat(From[Stat], true), FormatStat(To[Stat], true)));
		}
	}
	return FText::Join(FText::FromString(TEXT("\n")), Changes);
}

void FFPAContent::RefreshDescriptions()
{
	// Every module (and the suit) lists its numbers at each Mk, from the research table. The MAM's reward cards show
	// these descriptions when hovered, so the upgrades can be read before researching them.
	auto Section = [](const FText& Title, const TCHAR* Line)
	{
		const TArray<FText> Lines = LadderLines(Line);
		return Lines.Num() > 0
			? FText::Format(LOCTEXT("LadderSection", "{0}\n{1}"), Title, FText::Join(FText::FromString(TEXT("\n")), Lines))
			: FText::GetEmpty();
	};
	const FText ByMk = LOCTEXT("LadderByMk", "By Mk (Mk.1, then each MAM upgrade):");
	for (const FLineInfo& Info : GetLineInfos())
	{
		UFPAModuleDescriptor* Module = Info.Module ? Info.Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr;
		// Second lines of a module (walking speed, jetpack fuel and refill) are added to its main line's description below.
		if (!Module || FCString::Strcmp(Info.Line, FFPAContent::WalkLine) == 0
			|| FCString::Strcmp(Info.Line, FFPAIcons::JetpackFuel) == 0 || FCString::Strcmp(Info.Line, FFPAIcons::JetpackRefill) == 0
			|| FCString::Strcmp(Info.Line, FFPAIcons::HoverEfficiency) == 0)
		{
			continue;
		}
		TArray<FText> Sections;
		Sections.Add(Section(ByMk, Info.Line));
		if (Info.Module == UFPADesc_Module_SprintServos::StaticClass())
		{
			Sections.Add(Section(LOCTEXT("LadderWalk", "Walking speed (Stride Assist research):"), FFPAContent::WalkLine));
		}
		if (Info.Module == UFPADesc_Module_JetpackThrusters::StaticClass())
		{
			Sections.Add(Section(LOCTEXT("LadderJetFuel", "Fuel use (Jetpack Fuel Injectors research):"), FFPAIcons::JetpackFuel));
			Sections.Add(Section(LOCTEXT("LadderJetRefill", "Refill speed (Jetpack Refill research):"), FFPAIcons::JetpackRefill));
		}
		if (Info.Module == UFPADesc_Module_HoverThrusters::StaticClass())
		{
			Sections.Add(Section(LOCTEXT("LadderHoverEff", "Energy use (Hover Efficiency research):"), FFPAIcons::HoverEfficiency));
		}
		if (Info.Module == UFPADesc_Module_BatteryCell::StaticClass())
		{
			Sections.Add(Section(LOCTEXT("LadderSuitCell", "While installed, Suit Power Cell research (FICSIT Power tree):"), FFPAIcons::SuitCell));
		}
		if (Info.Module == UFPADesc_Module_Capacitor::StaticClass())
		{
			Sections.Add(Section(LOCTEXT("LadderSuitCharger", "While installed, Suit Charger research (FICSIT Power tree):"), FFPAIcons::SuitCharger));
		}
		Sections.RemoveAll([](const FText& Text) { return Text.IsEmpty(); });
		Module->SetUpgradeText(FText::Join(FText::FromString(TEXT("\n\n")), Sections));
	}

	TArray<FText> SuitSections = {
		Section(LOCTEXT("LadderRacks", "Module Racks (FICSIT Power tree):"), FFPAIcons::ModuleRack),
		Section(LOCTEXT("LadderPower", "Power Management (FICSIT Power tree):"), FFPAIcons::PowerManagement),
	};
	SuitSections.RemoveAll([](const FText& Text) { return Text.IsEmpty(); });
	GetMutableDefault<UFPADesc_PowerArmor>()->SetUpgradeText(FText::Join(FText::FromString(TEXT("\n\n")), SuitSections));
}

#undef LOCTEXT_NAMESPACE
