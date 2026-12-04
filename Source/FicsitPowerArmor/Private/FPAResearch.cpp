#include "FPAResearch.h"
#include "FicsitPowerArmorModule.h"
#include "FGSchematicManager.h"
#include "Unlocks/FGUnlock.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	/**
	 * The MAM node's data is a Blueprint struct (MAMTree_NodeData_Struct) whose field names carry generated suffixes,
	 * like "Schematic_27_3663A42446FDB4387D0C81AFC23E225B". Find fields by the part before the first underscore.
	 */
	FProperty* FindResearchField(const UStruct* Struct, const TCHAR* Name)
	{
		const FString Prefix = FString(Name) + TEXT("_");
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			if (It->GetName() == Name || It->GetName().StartsWith(Prefix))
			{
				return *It;
			}
		}
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("MAM node data has no field %s in %s"), Name, *Struct->GetName());
		return nullptr;
	}

	/** Writes a grid position into an IntVector2D Blueprint struct (fields X_..., Y_...). */
	void WriteGridPoint(const UScriptStruct* PointStruct, void* PointData, FIntPoint Point)
	{
		if (FIntProperty* X = CastField<FIntProperty>(FindResearchField(PointStruct, TEXT("X"))))
		{
			X->SetPropertyValue_InContainer(PointData, Point.X);
		}
		if (FIntProperty* Y = CastField<FIntProperty>(FindResearchField(PointStruct, TEXT("Y"))))
		{
			Y->SetPropertyValue_InContainer(PointData, Point.Y);
		}
	}

	/** Appends one grid point to an array-of-IntVector2D property. */
	void AddGridPoint(FArrayProperty* ArrayProp, void* Container, FIntPoint Point)
	{
		const FStructProperty* Inner = ArrayProp ? CastField<FStructProperty>(ArrayProp->Inner) : nullptr;
		if (!Inner)
		{
			return;
		}
		FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Container));
		const int32 Index = Helper.AddValue();
		WriteGridPoint(Inner->Struct, Helper.GetRawPtr(Index), Point);
	}

	void KeepResearchObjectAlive(UObject* Object)
	{
		// Hung off class defaults at runtime: see KeepAlive in FPAContent.cpp for why these must be rooted.
		if (Object && !Object->IsRooted())
		{
			Object->AddToRoot();
		}
	}

	template <typename T>
	void SetReflected(UObject* Object, const TCHAR* PropertyName, const T& Value)
	{
		if (FProperty* Prop = Object->GetClass()->FindPropertyByName(PropertyName))
		{
			*Prop->ContainerPtrToValuePtr<T>(Object) = Value;
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("%s has no property %s"), *Object->GetClass()->GetName(), PropertyName);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void UFPASchematicPurchasedDependency::SetSchematics(const TArray<TSubclassOf<UFGSchematic>>& Schematics)
{
	mSchematics = Schematics;
	mRequireAllSchematicsToBePurchased = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Research table

namespace
{
	/** Base-game items used in research costs. */
	namespace ResearchItems
	{
		const TCHAR* Screw = TEXT("/Game/FactoryGame/Resource/Parts/IronScrew/Desc_IronScrew.Desc_IronScrew_C");
		const TCHAR* Wire = TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C");
		const TCHAR* Cable = TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C");
		const TCHAR* ReinforcedPlate = TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/Desc_IronPlateReinforced.Desc_IronPlateReinforced_C");
		const TCHAR* Rotor = TEXT("/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C");
		const TCHAR* ModularFrame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/Desc_ModularFrame.Desc_ModularFrame_C");
		const TCHAR* SteelBeam = TEXT("/Game/FactoryGame/Resource/Parts/SteelPlate/Desc_SteelPlate.Desc_SteelPlate_C");
		const TCHAR* SteelPipe = TEXT("/Game/FactoryGame/Resource/Parts/SteelPipe/Desc_SteelPipe.Desc_SteelPipe_C");
		const TCHAR* Stator = TEXT("/Game/FactoryGame/Resource/Parts/Stator/Desc_Stator.Desc_Stator_C");
		const TCHAR* Motor = TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C");
		const TCHAR* Quickwire = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedWire/Desc_HighSpeedWire.Desc_HighSpeedWire_C");
		const TCHAR* Rubber = TEXT("/Game/FactoryGame/Resource/Parts/Rubber/Desc_Rubber.Desc_Rubber_C");
		const TCHAR* Plastic = TEXT("/Game/FactoryGame/Resource/Parts/Plastic/Desc_Plastic.Desc_Plastic_C");
		const TCHAR* CircuitBoard = TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoard/Desc_CircuitBoard.Desc_CircuitBoard_C");
		const TCHAR* Computer = TEXT("/Game/FactoryGame/Resource/Parts/Computer/Desc_Computer.Desc_Computer_C");
		const TCHAR* HeavyFrame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/Desc_ModularFrameHeavy.Desc_ModularFrameHeavy_C");
		const TCHAR* CrystalOscillator = TEXT("/Game/FactoryGame/Resource/Parts/CrystalOscillator/Desc_CrystalOscillator.Desc_CrystalOscillator_C");
	}

	/** Base-game textures used as research icons. */
	namespace ResearchIcons
	{
		const TCHAR* Battery = TEXT("/Game/FactoryGame/Resource/Parts/Battery/UI/IconDesc_Battery_256.IconDesc_Battery_256");
		const TCHAR* Connector = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedConnector/UI/IconDesc_HighSpeedConnector_256.IconDesc_HighSpeedConnector_256");
		const TCHAR* CircuitBoard = TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoard/UI/IconDesc_CircuitBoard_256.IconDesc_CircuitBoard_256");
		const TCHAR* Computer = TEXT("/Game/FactoryGame/Resource/Parts/Computer/UI/IconDesc_Computer_256.IconDesc_Computer_256");
		const TCHAR* Oscillator = TEXT("/Game/FactoryGame/Resource/Parts/CrystalOscillator/UI/IconDesc_CrystalOscillator_256.IconDesc_CrystalOscillator_256");
		const TCHAR* Stator = TEXT("/Game/FactoryGame/Resource/Parts/Stator/UI/IconDesc_Stator_256.IconDesc_Stator_256");
		const TCHAR* Biofuel = TEXT("/Game/FactoryGame/Resource/Parts/SolidBiofuel/UI/IconDesc_SolidBiofuel_256.IconDesc_SolidBiofuel_256");
		const TCHAR* Rotor = TEXT("/Game/FactoryGame/Resource/Parts/Rotor/UI/IconDesc_Rotor_256.IconDesc_Rotor_256");
		const TCHAR* Motor = TEXT("/Game/FactoryGame/Resource/Parts/Motor/UI/IconDesc_Engine_256.IconDesc_Engine_256");
		const TCHAR* Stilts = TEXT("/Game/FactoryGame/Equipment/JumpingStilts/UI/IconDesc_SprintingStilts_256.IconDesc_SprintingStilts_256");
		const TCHAR* Zipline = TEXT("/Game/FactoryGame/Equipment/Zipline/UI/IconDesc_Zipline_256.IconDesc_Zipline_256");
		const TCHAR* Frame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/UI/IconDesc_ModularFrame_256.IconDesc_ModularFrame_256");
		const TCHAR* HeavyFrame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/UI/IconDesc_ModularFrameHeavy_256.IconDesc_ModularFrameHeavy_256");
		const TCHAR* Plate = TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/UI/IconDesc_ReinforcedIronPlates_256.IconDesc_ReinforcedIronPlates_256");
		const TCHAR* Filter = TEXT("/Game/FactoryGame/Resource/Parts/Filter/UI/IconDesc_GasMaskFilter_256.IconDesc_GasMaskFilter_256");
		const TCHAR* Inhaler = TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/UI/Inhaler_256.Inhaler_256");
		const TCHAR* SteelBeam = TEXT("/Game/FactoryGame/Resource/Parts/SteelPlate/UI/IconDesc_SteelBeam_256.IconDesc_SteelBeam_256");
	}

	struct FResearchCost
	{
		const TCHAR* Item;
		int32 Amount;
	};

	struct FResearchDef
	{
		const TCHAR* ClassName;   // without the U prefix
		FText Name;
		FText Flavor;
		FIntPoint Coordinates;    // column, row in the MAM tree
		TArray<const TCHAR*> ParentNames;  // class names of the research needed first (all of them)
		float Seconds;
		TArray<FResearchCost> Cost;
		const TCHAR* Icon;
		FFPAResearchEffect Effect;
	};

	/** One effect field set: Fx(&FFPAResearchEffect::SprintSpeed, 0.1f). */
	template <typename T>
	FFPAResearchEffect Fx(T FFPAResearchEffect::* Field, T Value)
	{
		FFPAResearchEffect Effect;
		Effect.*Field = Value;
		return Effect;
	}

	FFPAResearchEffect operator+(FFPAResearchEffect A, const FFPAResearchEffect& B)
	{
		A.Add(B);
		return A;
	}

	/**
	 * The whole tree. Columns: 0 suit power, 1 power modules, 2 sprint, 3 walking, 4 jump, 5 zipline and landing,
	 * 6 protection modules, 7 module slots. Each column is a chain: a node needs the one above it.
	 */
	const TArray<FResearchDef>& GetResearchDefs()
	{
		using E = FFPAResearchEffect;
		using namespace ResearchItems;
		static const TArray<FResearchDef> Defs = {
			// Suit power
			{ TEXT("FPAResearch_PowerCell1"), LOCTEXT("RPowerCell1", "Suit Power Cell Mk.1"), LOCTEXT("RPowerCell1F", "A bigger cell in the suit itself."),
				{3, 0}, {}, 60.f, {{ReinforcedPlate, 20}, {Wire, 100}}, ResearchIcons::Battery, Fx(&E::BaseCapacity, 50.f) },
			{ TEXT("FPAResearch_Charger1"), LOCTEXT("RCharger1", "Suit Charger Mk.1"), LOCTEXT("RCharger1F", "Better induction coils for the suit's built-in charger."),
				{2, 0}, {TEXT("FPAResearch_PowerCell1")}, 90.f, {{Rotor, 25}, {Cable, 100}}, ResearchIcons::Connector, Fx(&E::BaseRecharge, 0.25f) },
			{ TEXT("FPAResearch_PowerCell2"), LOCTEXT("RPowerCell2", "Suit Power Cell Mk.2"), LOCTEXT("RPowerCell2F", "Layered cells packed into the suit's frame."),
				{1, 1}, {TEXT("FPAResearch_Charger1")}, 120.f, {{ModularFrame, 10}, {SteelBeam, 30}}, ResearchIcons::Battery, Fx(&E::BaseCapacity, 100.f) },
			{ TEXT("FPAResearch_Charger2"), LOCTEXT("RCharger2", "Suit Charger Mk.2"), LOCTEXT("RCharger2F", "A stator-driven charger that keeps up with heavy use."),
				{1, 2}, {TEXT("FPAResearch_PowerCell2")}, 180.f, {{Stator, 10}, {CircuitBoard, 20}}, ResearchIcons::Stator, Fx(&E::BaseRecharge, 0.5f) },
			{ TEXT("FPAResearch_Efficiency1"), LOCTEXT("REfficiency1", "Power Management Mk.1"), LOCTEXT("REfficiency1F", "Smarter power routing between the suit's modules."),
				{1, 3}, {TEXT("FPAResearch_Charger2"), TEXT("FPAResearch_CapacitorCoils")}, 240.f, {{Computer, 5}, {Quickwire, 100}}, ResearchIcons::Computer, Fx(&E::EnergyCostReduction, 0.15f) },
			{ TEXT("FPAResearch_Efficiency2"), LOCTEXT("REfficiency2", "Power Management Mk.2"), LOCTEXT("REfficiency2F", "Oscillator-timed power delivery wastes almost nothing."),
				{1, 4}, {TEXT("FPAResearch_Efficiency1")}, 300.f, {{CrystalOscillator, 5}, {HeavyFrame, 5}}, ResearchIcons::Oscillator, Fx(&E::EnergyCostReduction, 0.15f) },

			// Power modules
			{ TEXT("FPAResearch_DenseCells"), LOCTEXT("RDenseCells", "High-Density Battery Cells"), LOCTEXT("RDenseCellsF", "Battery Cell Modules hold more."),
				{0, 1}, {TEXT("FPAResearch_PowerCell2")}, 90.f, {{Rotor, 20}, {Cable, 100}}, ResearchIcons::Battery, Fx(&E::BatteryBoost, 0.5f) },
			{ TEXT("FPAResearch_CapacitorCoils"), LOCTEXT("RCapacitorCoils", "Capacitor Coils"), LOCTEXT("RCapacitorCoilsF", "Capacitor Modules charge faster."),
				{0, 2}, {TEXT("FPAResearch_DenseCells")}, 120.f, {{Stator, 5}, {Quickwire, 100}}, ResearchIcons::Connector, Fx(&E::CapacitorBoost, 0.5f) },
			{ TEXT("FPAResearch_GeneratorTuning"), LOCTEXT("RGeneratorTuning", "Fuel Generator Tuning"), LOCTEXT("RGeneratorTuningF", "A hotter, cleaner burn in the Fuel Generator Module."),
				{0, 3}, {TEXT("FPAResearch_CapacitorCoils")}, 180.f, {{Motor, 10}, {SteelPipe, 30}}, ResearchIcons::Biofuel,
				Fx(&E::GeneratorRateBoost, 1.f) + Fx(&E::GeneratorEfficiency, 0.25f) },

			// Sprint
			{ TEXT("FPAResearch_Sprint1"), LOCTEXT("RSprint1", "Sprint Actuators Mk.1"), LOCTEXT("RSprint1F", "Retuned leg actuators for a faster sprint."),
				{4, 0}, {TEXT("FPAResearch_PowerCell1")}, 60.f, {{Rotor, 25}, {Wire, 100}}, ResearchIcons::Rotor, Fx(&E::SprintSpeed, 0.25f) },
			{ TEXT("FPAResearch_Sprint2"), LOCTEXT("RSprint2", "Sprint Actuators Mk.2"), LOCTEXT("RSprint2F", "Stiffer frames let the actuators push harder."),
				{4, 1}, {TEXT("FPAResearch_Sprint1")}, 120.f, {{ModularFrame, 10}, {Rotor, 25}}, ResearchIcons::Frame, Fx(&E::SprintSpeed, 0.5f) },
			{ TEXT("FPAResearch_Sprint3"), LOCTEXT("RSprint3", "Sprint Actuators Mk.3"), LOCTEXT("RSprint3F", "Motor-driven joints for the fastest pioneer FICSIT will insure."),
				{4, 2}, {TEXT("FPAResearch_Sprint2"), TEXT("FPAResearch_Stride2")}, 180.f, {{Motor, 10}, {Quickwire, 100}}, ResearchIcons::Motor, Fx(&E::SprintSpeed, 1.f) },

			// Walking
			{ TEXT("FPAResearch_Stride1"), LOCTEXT("RStride1", "Stride Assist Mk.1"), LOCTEXT("RStride1F", "The suit helps every step, not just sprints."),
				{5, 1}, {TEXT("FPAResearch_Sprint1")}, 60.f, {{ReinforcedPlate, 20}, {Screw, 200}}, ResearchIcons::Plate, Fx(&E::WalkSpeed, 0.2f) },
			{ TEXT("FPAResearch_Stride2"), LOCTEXT("RStride2", "Stride Assist Mk.2"), LOCTEXT("RStride2F", "Steel-reinforced knee braces."),
				{5, 2}, {TEXT("FPAResearch_Stride1")}, 120.f, {{SteelBeam, 20}, {Rotor, 20}}, ResearchIcons::SteelBeam, Fx(&E::WalkSpeed, 0.4f) },
			{ TEXT("FPAResearch_Stride3"), LOCTEXT("RStride3", "Stride Assist Mk.3"), LOCTEXT("RStride3F", "Rubber-damped motors in the hips and knees."),
				{5, 3}, {TEXT("FPAResearch_Stride2")}, 180.f, {{Motor, 10}, {Rubber, 50}}, ResearchIcons::Motor, Fx(&E::WalkSpeed, 0.8f) },

			// Jump
			{ TEXT("FPAResearch_Jump1"), LOCTEXT("RJump1", "Jump Boosters Mk.1"), LOCTEXT("RJump1F", "More thrust from the Jump Boosters Module."),
				{6, 1}, {TEXT("FPAResearch_Stride1")}, 60.f, {{ReinforcedPlate, 20}, {Rotor, 20}}, ResearchIcons::Stilts, Fx(&E::JumpVelocity, 0.15f) },
			{ TEXT("FPAResearch_Jump2"), LOCTEXT("RJump2", "Jump Boosters Mk.2"), LOCTEXT("RJump2F", "Wider nozzles on the calf thrusters."),
				{6, 2}, {TEXT("FPAResearch_Jump1")}, 120.f, {{ModularFrame, 10}, {SteelPipe, 30}}, ResearchIcons::Stilts, Fx(&E::JumpVelocity, 0.25f) },
			{ TEXT("FPAResearch_Jump3"), LOCTEXT("RJump3", "Jump Boosters Mk.3"), LOCTEXT("RJump3F", "Motor-assisted launch on every jump."),
				{6, 3}, {TEXT("FPAResearch_Jump2")}, 180.f, {{Motor, 10}, {Plastic, 50}}, ResearchIcons::Stilts, Fx(&E::JumpVelocity, 0.4f) },

			// Zipline and landing
			{ TEXT("FPAResearch_Zipline1"), LOCTEXT("RZipline1", "Zipline Motors Mk.1"), LOCTEXT("RZipline1F", "Routes suit power into your zipline grip."),
				{4, 3}, {TEXT("FPAResearch_Sprint3")}, 60.f, {{Rotor, 20}, {Cable, 200}}, ResearchIcons::Zipline, Fx(&E::ZiplineSpeed, 0.5f) },
			{ TEXT("FPAResearch_Zipline2"), LOCTEXT("RZipline2", "Zipline Motors Mk.2"), LOCTEXT("RZipline2F", "A proper motor in the grip."),
				{4, 4}, {TEXT("FPAResearch_Zipline1")}, 120.f, {{Motor, 5}, {Cable, 200}}, ResearchIcons::Zipline, Fx(&E::ZiplineSpeed, 1.f) },
			{ TEXT("FPAResearch_ShockAbsorbers"), LOCTEXT("RShockAbsorbers", "Shock Absorbers"), LOCTEXT("RShockAbsorbersF", "Fall Dampeners Modules recover energy from the landing."),
				{6, 4}, {TEXT("FPAResearch_Jump3")}, 120.f, {{SteelPipe, 30}, {Rubber, 30}}, ResearchIcons::Frame, Fx(&E::FallCostReduction, 0.6f) },

			// Protection modules
			{ TEXT("FPAResearch_Plating"), LOCTEXT("RPlating", "Composite Plating"), LOCTEXT("RPlatingF", "Armor Plating Modules made of steel and rubber layers."),
				{2, 1}, {TEXT("FPAResearch_Charger1"), TEXT("FPAResearch_Expansion1")}, 120.f, {{ReinforcedPlate, 40}, {SteelBeam, 20}}, ResearchIcons::Plate,
				Fx(&E::ArmorPerPlate, 0.1f) + Fx(&E::ArmorCap, 0.15f) },
			{ TEXT("FPAResearch_FilterEfficiency"), LOCTEXT("RFilterEfficiency", "Filter Efficiency"), LOCTEXT("RFilterEfficiencyF", "Gas Filter and Radiation Shielding Modules work with less power."),
				{2, 2}, {TEXT("FPAResearch_Plating")}, 120.f, {{Rubber, 30}, {Plastic, 30}}, ResearchIcons::Filter, Fx(&E::HazardCostReduction, 0.5f) },
			{ TEXT("FPAResearch_ShieldEmitters"), LOCTEXT("RShieldEmitters", "Shield Emitters"), LOCTEXT("RShieldEmittersF", "A tighter field for the Energy Shield Module."),
				{2, 3}, {TEXT("FPAResearch_FilterEfficiency")}, 180.f, {{Stator, 10}, {CircuitBoard, 20}}, ResearchIcons::Stator, Fx(&E::ShieldCostReduction, 0.4f) },
			{ TEXT("FPAResearch_NanoRepair"), LOCTEXT("RNanoRepair", "Nano-Repair"), LOCTEXT("RNanoRepairF", "Faster micro-injectors for the Auto-Repair Module."),
				{2, 4}, {TEXT("FPAResearch_ShieldEmitters")}, 240.f, {{Computer, 5}, {Rubber, 50}}, ResearchIcons::Inhaler, Fx(&E::RepairRateBoost, 1.f) },

			// Module slots
			{ TEXT("FPAResearch_Expansion1"), LOCTEXT("RExpansion1", "Module Rack Mk.1"), LOCTEXT("RExpansion1F", "Room for more modules on the suit."),
				{3, 1}, {TEXT("FPAResearch_PowerCell1")}, 120.f, {{ModularFrame, 20}, {Rotor, 50}}, ResearchIcons::Frame, Fx(&E::ExtraSlots, 2) },
			{ TEXT("FPAResearch_Expansion2"), LOCTEXT("RExpansion2", "Module Rack Mk.2"), LOCTEXT("RExpansion2F", "A heavier frame carries more modules."),
				{3, 2}, {TEXT("FPAResearch_Expansion1")}, 180.f, {{HeavyFrame, 10}, {CircuitBoard, 20}}, ResearchIcons::HeavyFrame, Fx(&E::ExtraSlots, 2) },
			{ TEXT("FPAResearch_Expansion3"), LOCTEXT("RExpansion3", "Module Rack Mk.3"), LOCTEXT("RExpansion3F", "Every free inch of the suit holds a module."),
				{3, 3}, {TEXT("FPAResearch_Expansion2")}, 300.f, {{Computer, 10}, {CrystalOscillator, 10}}, ResearchIcons::Computer, Fx(&E::ExtraSlots, 2) },
		};
		return Defs;
	}

	const FResearchDef* FindResearchDef(const UClass* Class)
	{
		const FString Name = Class ? Class->GetName() : FString();
		return GetResearchDefs().FindByPredicate([&Name](const FResearchDef& Def) { return Name == Def.ClassName; });
	}

	UClass* FindResearchClass(const TCHAR* ClassName)
	{
		return ClassName ? FindObject<UClass>(FTopLevelAssetPath(TEXT("/Script/FicsitPowerArmor"), ClassName)) : nullptr;
	}

	FText Percent(float Share)
	{
		return FText::AsNumber(FMath::RoundToInt(Share * 100.f));
	}
}

void FFPAResearchEffect::Add(const FFPAResearchEffect& Other)
{
	BaseCapacity += Other.BaseCapacity;
	BaseRecharge += Other.BaseRecharge;
	EnergyCostReduction += Other.EnergyCostReduction;
	BatteryBoost += Other.BatteryBoost;
	CapacitorBoost += Other.CapacitorBoost;
	GeneratorRateBoost += Other.GeneratorRateBoost;
	GeneratorEfficiency += Other.GeneratorEfficiency;
	SprintSpeed += Other.SprintSpeed;
	WalkSpeed += Other.WalkSpeed;
	JumpVelocity += Other.JumpVelocity;
	ZiplineSpeed += Other.ZiplineSpeed;
	FallCostReduction += Other.FallCostReduction;
	ArmorPerPlate += Other.ArmorPerPlate;
	ArmorCap += Other.ArmorCap;
	HazardCostReduction += Other.HazardCostReduction;
	ShieldCostReduction += Other.ShieldCostReduction;
	RepairRateBoost += Other.RepairRateBoost;
	ExtraSlots += Other.ExtraSlots;
}

FText FFPAResearchEffect::Describe() const
{
	TArray<FText> Lines;
	auto Line = [&Lines](bool bHas, const FText& Text) { if (bHas) { Lines.Add(Text); } };
	Line(BaseCapacity > 0.f, FText::Format(LOCTEXT("EBaseCapacity", "+{0} MJ suit capacity"), FText::AsNumber(BaseCapacity)));
	Line(BaseRecharge > 0.f, FText::Format(LOCTEXT("EBaseRecharge", "+{0} MJ/s suit recharge"), FText::AsNumber(BaseRecharge)));
	Line(EnergyCostReduction > 0.f, FText::Format(LOCTEXT("ECost", "All modules use {0}% less energy"), Percent(EnergyCostReduction)));
	Line(BatteryBoost > 0.f, FText::Format(LOCTEXT("EBattery", "Battery Cell Modules hold {0}% more"), Percent(BatteryBoost)));
	Line(CapacitorBoost > 0.f, FText::Format(LOCTEXT("ECapacitor", "Capacitor Modules charge {0}% faster"), Percent(CapacitorBoost)));
	Line(GeneratorRateBoost > 0.f, FText::Format(LOCTEXT("EGenRate", "Fuel Generator Modules charge {0}% faster"), Percent(GeneratorRateBoost)));
	Line(GeneratorEfficiency > 0.f, FText::Format(LOCTEXT("EGenEff", "Fuel Generator Modules keep {0}% more of each fuel's energy"), Percent(GeneratorEfficiency)));
	Line(SprintSpeed > 0.f, FText::Format(LOCTEXT("ESprint", "+{0}% sprint speed"), Percent(SprintSpeed)));
	Line(WalkSpeed > 0.f, FText::Format(LOCTEXT("EWalk", "+{0}% walking speed"), Percent(WalkSpeed)));
	Line(JumpVelocity > 0.f, FText::Format(LOCTEXT("EJump", "Jump Boosters Modules jump higher (+{0}% launch speed)"), Percent(JumpVelocity)));
	Line(ZiplineSpeed > 0.f, FText::Format(LOCTEXT("EZipline", "+{0}% zipline speed"), Percent(ZiplineSpeed)));
	Line(FallCostReduction > 0.f, FText::Format(LOCTEXT("EFall", "Fall Dampeners Modules use {0}% less energy"), Percent(FallCostReduction)));
	Line(ArmorPerPlate > 0.f, FText::Format(LOCTEXT("EArmor", "Each Armor Plating Module blocks {0}% more damage"), Percent(ArmorPerPlate)));
	Line(ArmorCap > 0.f, FText::Format(LOCTEXT("EArmorCap", "Plating can block up to {0}% more in total"), Percent(ArmorCap)));
	Line(HazardCostReduction > 0.f, FText::Format(LOCTEXT("EHazard", "Gas Filter and Radiation Shielding Modules use {0}% less energy"), Percent(HazardCostReduction)));
	Line(ShieldCostReduction > 0.f, FText::Format(LOCTEXT("EShield", "Energy Shield Modules use {0}% less energy"), Percent(ShieldCostReduction)));
	Line(RepairRateBoost > 0.f, FText::Format(LOCTEXT("ERepair", "Auto-Repair Modules heal {0}% faster"), Percent(RepairRateBoost)));
	Line(ExtraSlots > 0, FText::Format(LOCTEXT("ESlots", "+{0} module slots"), FText::AsNumber(ExtraSlots)));
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

FFPAResearchEffect FFPAResearchEffect::GetPurchased(const UObject* WorldContext)
{
	FFPAResearchEffect Total;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AFGSchematicManager* Manager = World ? AFGSchematicManager::Get(World) : nullptr;
	if (!Manager)
	{
		return Total;
	}
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		if (Manager->IsSchematicPurchased(Research))
		{
			Total.Add(Research->GetDefaultObject<UFPAResearchSchematic>()->Effect);
		}
	}
	return Total;
}

// ---------------------------------------------------------------------------------------------------------------------

UFPAResearchSchematic::UFPAResearchSchematic()
{
	mType = ESchematicType::EST_MAM;
	mTechTier = 0;
	mTimeToComplete = 60.f;

	// GetClass() is the subclass being built, so each research reads its own row of the table.
	if (const FResearchDef* Def = FindResearchDef(GetClass()))
	{
		mDisplayName = Def->Name;
		mDescription = FText::Format(LOCTEXT("ResearchDesc", "{0}\n\n{1}\n\nWorks while you wear the FICSIT Power Armor and it has energy."),
			Def->Flavor, Def->Effect.Describe());
		mTimeToComplete = Def->Seconds;
		TreeCoordinates = Def->Coordinates;
		Effect = Def->Effect;
	}
}

void UFPAResearchSchematic::Setup(UClass* InfoUnlockClass)
{
	const FResearchDef* Def = FindResearchDef(GetClass());
	if (!Def)
	{
		return;
	}

	Parents.Reset();
	for (const TCHAR* ParentName : Def->ParentNames)
	{
		if (UClass* ParentClass = FindResearchClass(ParentName))
		{
			Parents.Add(ParentClass);
		}
	}

	mCost.Reset();
	for (const FResearchCost& Cost : Def->Cost)
	{
		UClass* Item = LoadClass<UFGItemDescriptor>(nullptr, Cost.Item);
		KeepResearchObjectAlive(Item);
		if (Item)
		{
			mCost.Add(FItemAmount(Item, Cost.Amount));
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("Missing research cost item %s"), Cost.Item);
		}
	}

	UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, Def->Icon);
	KeepResearchObjectAlive(Icon);
	mSmallSchematicIcon = Icon;
	mSchematicIcon.SetResourceObject(Icon);
	mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);

	// The research has no recipe to give; an info-only unlock shows what it does on the MAM's reward card.
	mUnlocks.Reset();
	if (InfoUnlockClass)
	{
		UFGUnlock* Info = NewObject<UFGUnlock>(this, InfoUnlockClass);
		KeepResearchObjectAlive(Info);
		SetReflected(Info, TEXT("mUnlockName"), mDisplayName);
		SetReflected(Info, TEXT("mUnlockDescription"), Def->Effect.Describe());
		SetReflected(Info, TEXT("mUnlockIconBig"), TObjectPtr<UTexture2D>(Icon));
		SetReflected(Info, TEXT("mUnlockIconSmall"), TObjectPtr<UTexture2D>(Icon));
		mUnlocks.Add(Info);
	}

	mSchematicDependencies.Reset();
	if (Parents.Num() > 0)
	{
		UFPASchematicPurchasedDependency* Dependency = NewObject<UFPASchematicPurchasedDependency>(this);
		KeepResearchObjectAlive(Dependency);
		Dependency->SetSchematics(TArray<TSubclassOf<UFGSchematic>>(Parents));
		mSchematicDependencies.Add(Dependency);
	}
}

const TArray<TSubclassOf<UFPAResearchSchematic>>& UFPAResearchSchematic::GetAll()
{
	static TArray<TSubclassOf<UFPAResearchSchematic>> All;
	if (All.Num() == 0)
	{
		for (const FResearchDef& Def : GetResearchDefs())
		{
			if (UClass* Class = FindResearchClass(Def.ClassName))
			{
				All.Add(Class);
			}
			else
			{
				UE_LOG(LogFicsitPowerArmor, Error, TEXT("Research class %s not found"), Def.ClassName);
			}
		}
	}
	return All;
}

// ---------------------------------------------------------------------------------------------------------------------

UFPAResearchTree_PowerArmor::UFPAResearchTree_PowerArmor()
{
	mPreUnlockDisplayName = LOCTEXT("TreePreName", "FICSIT Power Armor");
	mDisplayName = LOCTEXT("TreeName", "FICSIT Power Armor");
	mPreUnlockDescription = LOCTEXT("TreePreDesc", "Complete the FICSIT Power Armor milestone in the HUB to research upgrades for the suit.");
	mPostUnlockDescription = LOCTEXT("TreePostDesc", "Upgrades for the FICSIT Power Armor. They work while you wear the suit and it has energy.");
}

void UFPAResearchTree_PowerArmor::BuildNodes(UClass* NodeClass, UTexture2D* Icon, TSubclassOf<UFGSchematic> UnlockedBy)
{
	mResearchTreeIcon.SetResourceObject(Icon);
	mResearchTreeIcon.ImageSize = FVector2D(256.f, 256.f);

	mUnlockDependencies.Reset();
	if (UnlockedBy)
	{
		UFPASchematicPurchasedDependency* Dependency = NewObject<UFPASchematicPurchasedDependency>(this);
		KeepResearchObjectAlive(Dependency);
		Dependency->SetSchematics({ UnlockedBy });
		mUnlockDependencies.Add(Dependency);
	}

	mNodes.Reset();
	FStructProperty* DataProp = NodeClass ? CastField<FStructProperty>(NodeClass->FindPropertyByName(TEXT("mNodeDataStruct"))) : nullptr;
	if (!DataProp)
	{
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("MAM node class or its mNodeDataStruct is missing; the research tree will be empty"));
		return;
	}
	const UScriptStruct* DataStruct = DataProp->Struct;
	FClassProperty* SchematicProp = CastField<FClassProperty>(FindResearchField(DataStruct, TEXT("Schematic")));
	FStructProperty* CoordinatesProp = CastField<FStructProperty>(FindResearchField(DataStruct, TEXT("Coordinates")));
	FArrayProperty* ParentsProp = CastField<FArrayProperty>(FindResearchField(DataStruct, TEXT("Parents")));
	FMapProperty* RoadsProp = CastField<FMapProperty>(FindResearchField(DataStruct, TEXT("ChildrenAndRoads")));
	if (!SchematicProp || !CoordinatesProp)
	{
		return;
	}

	TMap<UClass*, void*> DataByResearch;
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		const UFPAResearchSchematic* Defaults = Research->GetDefaultObject<UFPAResearchSchematic>();
		UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(this, NodeClass);
		KeepResearchObjectAlive(Node);
		void* Data = DataProp->ContainerPtrToValuePtr<void>(Node);

		SchematicProp->SetObjectPropertyValue_InContainer(Data, Research.Get());
		WriteGridPoint(CoordinatesProp->Struct, CoordinatesProp->ContainerPtrToValuePtr<void>(Data), Defaults->TreeCoordinates);
		for (const TSubclassOf<UFPAResearchSchematic>& Parent : Defaults->Parents)
		{
			if (ParentsProp)
			{
				AddGridPoint(ParentsProp, Data, Parent->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates);
			}
		}
		DataByResearch.Add(Research.Get(), Data);
		mNodes.Add(Node);
	}

	// Roads: each parent lists its children, with the grid points the connecting line passes through.
	if (RoadsProp)
	{
		const FStructProperty* KeyProp = CastField<FStructProperty>(RoadsProp->KeyProp);
		const FStructProperty* RoadProp = CastField<FStructProperty>(RoadsProp->ValueProp);
		FArrayProperty* PointsProp = RoadProp ? CastField<FArrayProperty>(FindResearchField(RoadProp->Struct, TEXT("Points"))) : nullptr;
		for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
		{
			const UFPAResearchSchematic* Child = Research->GetDefaultObject<UFPAResearchSchematic>();
			for (const TSubclassOf<UFPAResearchSchematic>& Parent : Child->Parents)
			{
				void** ParentData = DataByResearch.Find(Parent.Get());
				if (!ParentData || !KeyProp || !RoadProp)
				{
					continue;
				}
				const FIntPoint From = Parent->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates;
				FScriptMapHelper Map(RoadsProp, RoadsProp->ContainerPtrToValuePtr<void>(*ParentData));
				const int32 Index = Map.AddDefaultValue_Invalid_NeedsRehash();
				WriteGridPoint(KeyProp->Struct, Map.GetKeyPtr(Index), Child->TreeCoordinates);
				if (PointsProp)
				{
					AddGridPoint(PointsProp, Map.GetValuePtr(Index), From);
					AddGridPoint(PointsProp, Map.GetValuePtr(Index), Child->TreeCoordinates);
				}
				Map.Rehash();
			}
		}
	}
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("MAM research tree built with %d nodes"), mNodes.Num());
}


#undef LOCTEXT_NAMESPACE
