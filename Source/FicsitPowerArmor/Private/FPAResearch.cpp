#include "FPAResearch.h"
#include "FPASettings.h"
#include "FicsitPowerArmorModule.h"
#include "FGSchematicManager.h"
#include "FPAContent.h"
#include "FPAIcons.h"
#include "Unlocks/FGUnlockRecipe.h"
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

	/**
	 * The cells a MAM road walks from Parent to Child (Parent left out, Child last): diagonal steps toward the child's
	 * column, then straight down. A diagonal step from an odd column stays on its row; from an even column it goes one
	 * row down, since odd columns are drawn half a row higher.
	 */
	TArray<FIntPoint> WalkRoad(FIntPoint Parent, FIntPoint Child)
	{
		TArray<FIntPoint> Path;
		FIntPoint At = Parent;
		while (At.X != Child.X && At.Y <= Child.Y)
		{
			const bool bOdd = (At.X % 2) != 0;
			At = FIntPoint(At.X + (Child.X > At.X ? 1 : -1), bOdd ? At.Y : At.Y + 1);
			Path.Add(At);
		}
		while (At.X == Child.X && At.Y < Child.Y)
		{
			++At.Y;
			Path.Add(At);
		}
		if (At != Child)
		{
			UE_LOG(LogFicsitPowerArmor, Warning, TEXT("MAM road (%d,%d) -> (%d,%d) can't be walked cell by cell; drawn straight"),
				Parent.X, Parent.Y, Child.X, Child.Y);
			Path.Add(Child);
		}
		// Every vanilla road ends with a straight step down into the child; one that ends diagonally makes the game draw
		// a stray line from the middle of the parent. Tools/retree.pl keeps the layout deep enough to avoid this.
		const FIntPoint Before = Path.Num() >= 2 ? Path[Path.Num() - 2] : Parent;
		if (Before.X != Child.X)
		{
			UE_LOG(LogFicsitPowerArmor, Warning, TEXT("MAM road (%d,%d) -> (%d,%d) ends diagonally; expect a stray line"),
				Parent.X, Parent.Y, Child.X, Child.Y);
		}
		return Path;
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
		const TCHAR* EncasedBeam = TEXT("/Game/FactoryGame/Resource/Parts/SteelPlateReinforced/Desc_SteelPlateReinforced.Desc_SteelPlateReinforced_C");
		const TCHAR* HighSpeedConnector = TEXT("/Game/FactoryGame/Resource/Parts/HighSpeedConnector/Desc_HighSpeedConnector.Desc_HighSpeedConnector_C");
		const TCHAR* AiLimiter = TEXT("/Game/FactoryGame/Resource/Parts/CircuitBoardHighSpeed/Desc_CircuitBoardHighSpeed.Desc_CircuitBoardHighSpeed_C");
		const TCHAR* Supercomputer = TEXT("/Game/FactoryGame/Resource/Parts/ComputerSuper/Desc_ComputerSuper.Desc_ComputerSuper_C");
		const TCHAR* FusedFrame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameFused/Desc_ModularFrameFused.Desc_ModularFrameFused_C");
		const TCHAR* TurboMotor = TEXT("/Game/FactoryGame/Resource/Parts/MotorLightweight/Desc_MotorLightweight.Desc_MotorLightweight_C");
		const TCHAR* Battery = TEXT("/Game/FactoryGame/Resource/Parts/Battery/Desc_Battery.Desc_Battery_C");
		const TCHAR* CopperSheet = TEXT("/Game/FactoryGame/Resource/Parts/CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C");
		const TCHAR* Alclad = TEXT("/Game/FactoryGame/Resource/Parts/AluminumPlate/Desc_AluminumPlate.Desc_AluminumPlate_C");
		const TCHAR* AluminumCasing = TEXT("/Game/FactoryGame/Resource/Parts/AluminumCasing/Desc_AluminumCasing.Desc_AluminumCasing_C");
		const TCHAR* CoolingSystem = TEXT("/Game/FactoryGame/Resource/Parts/CoolingSystem/Desc_CoolingSystem.Desc_CoolingSystem_C");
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
		const TCHAR* Frame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/UI/IconDesc_ModularFrame_256.IconDesc_ModularFrame_256");
		const TCHAR* HeavyFrame = TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/UI/IconDesc_ModularFrameHeavy_256.IconDesc_ModularFrameHeavy_256");
		const TCHAR* Plate = TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/UI/IconDesc_ReinforcedIronPlates_256.IconDesc_ReinforcedIronPlates_256");
		const TCHAR* Filter = TEXT("/Game/FactoryGame/Resource/Parts/Filter/UI/IconDesc_GasMaskFilter_256.IconDesc_GasMaskFilter_256");
		const TCHAR* Inhaler = TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/UI/Inhaler_256.Inhaler_256");
		const TCHAR* SteelBeam = TEXT("/Game/FactoryGame/Resource/Parts/SteelPlate/UI/IconDesc_SteelBeam_256.IconDesc_SteelBeam_256");
		const TCHAR* Iodine = TEXT("/Game/FactoryGame/Resource/Parts/IodineInfusedFilter/UI/IconDesc_HazmatFilter_256.IconDesc_HazmatFilter_256");
	}

	struct FResearchCost
	{
		const TCHAR* Item;
		int32 Amount;
	};

	/** The mod icon for a research line (FPAResearch_<Line><Mk>): each line shows the icon of what it upgrades. */
	const TCHAR* ResearchIconKey(const TCHAR* ClassName)
	{
		FString Line = FString(ClassName).RightChop(FCString::Strlen(TEXT("FPAResearch_")));
		while (Line.Len() > 0 && FChar::IsDigit(Line[Line.Len() - 1]))
		{
			Line.LeftChopInline(1);
		}
		static const TMap<FString, const TCHAR*> Keys = {
			{ TEXT("PowerCell"), FFPAIcons::SuitCell },
			{ TEXT("Charger"), FFPAIcons::SuitCharger },
			{ TEXT("Expansion"), FFPAIcons::ModuleRack },
			{ TEXT("Efficiency"), FFPAIcons::PowerManagement },
			{ TEXT("DenseCells"), FFPAIcons::BatteryCell },
			{ TEXT("Battery"), FFPAIcons::BatteryCell },
			{ TEXT("CapacitorCoils"), FFPAIcons::Capacitor },
			{ TEXT("Capacitor"), FFPAIcons::Capacitor },
			{ TEXT("GeneratorTuning"), FFPAIcons::FuelGenerator },
			{ TEXT("Generator"), FFPAIcons::FuelGenerator },
			{ TEXT("Stride"), FFPAIcons::StrideAssist },
			{ TEXT("Sprint"), FFPAIcons::SprintServos },
			{ TEXT("Jump"), FFPAIcons::JumpBoosters },
			{ TEXT("ShockAbsorbers"), FFPAIcons::FallDampeners },
			{ TEXT("Fall"), FFPAIcons::FallDampeners },
			{ TEXT("ShieldEmitters"), FFPAIcons::EnergyShield },
			{ TEXT("Shield"), FFPAIcons::EnergyShield },
			{ TEXT("Plating"), FFPAIcons::ArmorPlating },
			{ TEXT("Armor"), FFPAIcons::ArmorPlating },
			{ TEXT("NanoRepair"), FFPAIcons::AutoRepair },
			{ TEXT("Repair"), FFPAIcons::AutoRepair },
			{ TEXT("FilterEfficiency"), FFPAIcons::GasFilter },
			{ TEXT("Gas"), FFPAIcons::GasFilter },
			{ TEXT("Radiation"), FFPAIcons::RadiationShielding },
			{ TEXT("JetThrust"), FFPAIcons::JetpackThrusters },
			{ TEXT("JetFuel"), FFPAIcons::JetpackFuel },
			{ TEXT("JetRefill"), FFPAIcons::JetpackRefill },
			{ TEXT("HoverSpeed"), FFPAIcons::HoverThrusters },
			{ TEXT("HoverEff"), FFPAIcons::HoverEfficiency },
			{ TEXT("Boost"), FFPAIcons::BoostJets },
		};
		const TCHAR* const* Key = Keys.Find(Line);
		return Key ? *Key : nullptr;
	}

	/**
	 * The upgrade line a research belongs to (FFPAContent line keys): the same as its icon key, except that the walking
	 * speed research (Stride) is its own line next to Sprint, though both upgrade the Sprint Servos.
	 */
	const TCHAR* ResearchLineKey(const TCHAR* ClassName)
	{
		return FString(ClassName).StartsWith(TEXT("FPAResearch_Stride")) ? FFPAContent::WalkLine : ResearchIconKey(ClassName);
	}

	struct FResearchDef
	{
		EFPAResearchTree Tree;    // which MAM tree it's in
		const TCHAR* ClassName;   // without the U prefix
		FText Name;
		FText Flavor;
		FIntPoint Coordinates;    // column, row in the MAM tree
		TArray<const TCHAR*> ParentNames;  // class names of the research needed first (all of them)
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
	 * All 68 research, in four MAM trees, laid out in tier rows: each tree has one root (its weakest module's Mk.2) at
	 * the top, then every module heads its own column in the row below, with one Mk per row going down, so a row is a
	 * tier. In Power the Fuel Generator, Power Management and Module Rack columns are the odd ones, which the MAM draws
	 * half a row off, so they start a little lower. The map and its checker are Tools/retree.pl.
	 *
	 * Class names are kept from earlier versions so research already done carries over.
	 */
	const TArray<FResearchDef>& GetResearchDefs()
	{
		using E = FFPAResearchEffect;
		using T = EFPAResearchTree;
		using namespace ResearchItems;
		namespace I = ResearchIcons;
		const FFPAResearchEffect Generator = Fx(&E::GeneratorRateBoost, 1.f) + Fx(&E::GeneratorEfficiency, 0.05f);
		const FFPAResearchEffect Armor = Fx(&E::ArmorPerPlate, 0.2f) + Fx(&E::ArmorCap, 0.1f);
		static const TArray<FResearchDef> Defs = {
			// Trunk: the suit's own cell
			{ T::Power, TEXT("FPAResearch_PowerCell1"), LOCTEXT("RPowerCell1", "Suit Power Cell Mk.2"), LOCTEXT("RPowerCell1F", "A bigger cell in the suit itself. With a Battery Cell Module installed, the suit's own cell holds 200 MJ."),
				{3, 0}, {}, I::Battery, Fx(&E::BaseCapacity, 100.f) },
			{ T::Power, TEXT("FPAResearch_PowerCell2"), LOCTEXT("RPowerCell2", "Suit Power Cell Mk.3"), LOCTEXT("RPowerCell2F", "Layered cells packed into the suit's frame. With a Battery Cell Module installed, the suit's own cell holds 300 MJ."),
				{0, 2}, {TEXT("FPAResearch_PowerCell1")}, I::Battery, Fx(&E::BaseCapacity, 100.f) },
			{ T::Power, TEXT("FPAResearch_PowerCell3"), LOCTEXT("RPowerCell3", "Suit Power Cell Mk.4"), LOCTEXT("RPowerCell3F", "Every hollow in the suit's frame holds a cell. With a Battery Cell Module installed, the suit's own cell holds 400 MJ."),
				{0, 3}, {TEXT("FPAResearch_PowerCell2")}, I::Battery, Fx(&E::BaseCapacity, 100.f) },

			// Trunk: module slots
			{ T::Power, TEXT("FPAResearch_Expansion1"), LOCTEXT("RExpansion1", "Module Rack Mk.1"), LOCTEXT("RExpansion1F", "Room for one more module on the suit."),
				{3, 2}, {TEXT("FPAResearch_PowerCell1")}, I::Frame, Fx(&E::ExtraSlots, 1) },
			{ T::Power, TEXT("FPAResearch_Expansion2"), LOCTEXT("RExpansion2", "Module Rack Mk.2"), LOCTEXT("RExpansion2F", "A heavier frame carries another module."),
				{3, 3}, {TEXT("FPAResearch_Expansion1")}, I::HeavyFrame, Fx(&E::ExtraSlots, 1) },
			{ T::Power, TEXT("FPAResearch_Expansion3"), LOCTEXT("RExpansion3", "Module Rack Mk.3"), LOCTEXT("RExpansion3F", "Every free inch of the suit holds a module."),
				{3, 4}, {TEXT("FPAResearch_Expansion2")}, I::Computer, Fx(&E::ExtraSlots, 1) },

			// Suit charger
			{ T::Power, TEXT("FPAResearch_Charger1"), LOCTEXT("RCharger1", "Suit Charger Mk.2"), LOCTEXT("RCharger1F", "Better induction coils for the suit's built-in charger. With a Capacitor Module installed, the built-in charger gives 1.5 MJ/s."),
				{2, 1}, {TEXT("FPAResearch_PowerCell1")}, I::Connector, Fx(&E::BaseRecharge, 0.75f) },
			{ T::Power, TEXT("FPAResearch_Charger2"), LOCTEXT("RCharger2", "Suit Charger Mk.3"), LOCTEXT("RCharger2F", "A stator-driven charger that keeps up with heavy use. With a Capacitor Module installed, the built-in charger gives 2.25 MJ/s."),
				{2, 2}, {TEXT("FPAResearch_Charger1")}, I::Stator, Fx(&E::BaseRecharge, 0.75f) },
			{ T::Power, TEXT("FPAResearch_Charger3"), LOCTEXT("RCharger3", "Suit Charger Mk.4"), LOCTEXT("RCharger3F", "Oscillator-timed charging. With a Capacitor Module installed, the built-in charger gives 3 MJ/s."),
				{2, 3}, {TEXT("FPAResearch_Charger2")}, I::Oscillator, Fx(&E::BaseRecharge, 0.75f) },

			// Battery Cell Module
			{ T::Power, TEXT("FPAResearch_DenseCells"), LOCTEXT("RDenseCells", "Battery Cell Mk.2"), LOCTEXT("RDenseCellsF", "Denser cells. Each Battery Cell Module holds 200 MJ."),
				{4, 1}, {TEXT("FPAResearch_PowerCell1")}, I::Battery, Fx(&E::BatteryBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Battery3"), LOCTEXT("RBattery3", "Battery Cell Mk.3"), LOCTEXT("RBattery3F", "Rubber-sealed stacks. Each Battery Cell Module holds 300 MJ."),
				{4, 2}, {TEXT("FPAResearch_DenseCells")}, I::Battery, Fx(&E::BatteryBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Battery4"), LOCTEXT("RBattery4", "Battery Cell Mk.4"), LOCTEXT("RBattery4F", "Computer-balanced cells. Each Battery Cell Module holds 400 MJ."),
				{4, 3}, {TEXT("FPAResearch_Battery3")}, I::Battery, Fx(&E::BatteryBoost, 1.f) },

			// Capacitor Module
			{ T::Power, TEXT("FPAResearch_CapacitorCoils"), LOCTEXT("RCapacitorCoils", "Capacitor Mk.2"), LOCTEXT("RCapacitorCoilsF", "Tighter coils. Each Capacitor Module adds 1.5 MJ/s."),
				{6, 2}, {TEXT("FPAResearch_PowerCell1")}, I::Connector, Fx(&E::CapacitorBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Capacitor3"), LOCTEXT("RCapacitor3", "Capacitor Mk.3"), LOCTEXT("RCapacitor3F", "Quickwire windings. Each Capacitor Module adds 2.25 MJ/s."),
				{6, 3}, {TEXT("FPAResearch_CapacitorCoils")}, I::Connector, Fx(&E::CapacitorBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Capacitor4"), LOCTEXT("RCapacitor4", "Capacitor Mk.4"), LOCTEXT("RCapacitor4F", "Oscillator-tuned discharge. Each Capacitor Module adds 3 MJ/s."),
				{6, 4}, {TEXT("FPAResearch_Capacitor3")}, I::Oscillator, Fx(&E::CapacitorBoost, 1.f) },

			// Fuel Generator Module
			{ T::Power, TEXT("FPAResearch_GeneratorTuning"), LOCTEXT("RGeneratorTuning", "Fuel Generator Mk.2"), LOCTEXT("RGeneratorTuningF", "A hotter burn. Fuel Generator Module: 4 MJ/s, keeps 30% of the fuel's energy."),
				{1, 2}, {TEXT("FPAResearch_PowerCell1")}, I::Biofuel, Generator },
			{ T::Power, TEXT("FPAResearch_Generator3"), LOCTEXT("RGenerator3", "Fuel Generator Mk.3"), LOCTEXT("RGenerator3F", "A motor-fed burner. Fuel Generator Module: 6 MJ/s, keeps 35% of the fuel's energy."),
				{1, 3}, {TEXT("FPAResearch_GeneratorTuning")}, I::Biofuel, Generator },
			{ T::Power, TEXT("FPAResearch_Generator4"), LOCTEXT("RGenerator4", "Fuel Generator Mk.4"), LOCTEXT("RGenerator4F", "A clean, total burn. Fuel Generator Module: 8 MJ/s, keeps 40% of the fuel's energy."),
				{1, 4}, {TEXT("FPAResearch_Generator3")}, I::Biofuel, Generator },

			// Power management (needs both power module lines finished)
			{ T::Power, TEXT("FPAResearch_Efficiency1"), LOCTEXT("REfficiency1", "Power Management Mk.1"), LOCTEXT("REfficiency1F", "Smarter power routing between the suit's modules. Modules use 20% less energy."),
				{5, 2}, {TEXT("FPAResearch_PowerCell1")}, I::Computer, Fx(&E::EnergyCostReduction, 0.2f) },
			{ T::Power, TEXT("FPAResearch_Efficiency2"), LOCTEXT("REfficiency2", "Power Management Mk.2"), LOCTEXT("REfficiency2F", "Oscillator-timed power delivery. Modules use 40% less energy."),
				{5, 3}, {TEXT("FPAResearch_Efficiency1")}, I::Oscillator, Fx(&E::EnergyCostReduction, 0.2f) },
			{ T::Power, TEXT("FPAResearch_Efficiency3"), LOCTEXT("REfficiency3", "Power Management Mk.3"), LOCTEXT("REfficiency3F", "Nothing is wasted. Modules use 60% less energy."),
				{5, 4}, {TEXT("FPAResearch_Efficiency2")}, I::Computer, Fx(&E::EnergyCostReduction, 0.2f) },

			// Sprint Servos Module: sprint
			{ T::Movement, TEXT("FPAResearch_Sprint1"), LOCTEXT("RSprint1", "Sprint Servos Mk.2"), LOCTEXT("RSprint1F", "Retuned leg actuators. Sprint with Sprint Servos: 30 m/s."),
				{6, 2}, {TEXT("FPAResearch_Stride1")}, I::Rotor, Fx(&E::SprintSpeed, 1000.f) },
			{ T::Movement, TEXT("FPAResearch_Sprint2"), LOCTEXT("RSprint2", "Sprint Servos Mk.3"), LOCTEXT("RSprint2F", "Motor-driven joints. Sprint with Sprint Servos: 40 m/s."),
				{6, 3}, {TEXT("FPAResearch_Sprint1")}, I::Motor, Fx(&E::SprintSpeed, 1000.f) },
			{ T::Movement, TEXT("FPAResearch_Sprint3"), LOCTEXT("RSprint3", "Sprint Servos Mk.4"), LOCTEXT("RSprint3F", "The fastest pioneer FICSIT will insure. Sprint with Sprint Servos: 50 m/s."),
				{6, 4}, {TEXT("FPAResearch_Sprint2")}, I::Motor, Fx(&E::SprintSpeed, 1000.f) },

			// Sprint Servos Module: walking
			{ T::Movement, TEXT("FPAResearch_Stride1"), LOCTEXT("RStride1", "Stride Assist Mk.2"), LOCTEXT("RStride1F", "The servos help every step, not just sprints. Walk with Sprint Servos: 15 m/s."),
				{3, 0}, {}, I::Plate, Fx(&E::WalkSpeed, 500.f) },
			{ T::Movement, TEXT("FPAResearch_Stride2"), LOCTEXT("RStride2", "Stride Assist Mk.3"), LOCTEXT("RStride2F", "Rubber-damped knee braces. Walk with Sprint Servos: 20 m/s."),
				{0, 2}, {TEXT("FPAResearch_Stride1")}, I::SteelBeam, Fx(&E::WalkSpeed, 500.f) },
			{ T::Movement, TEXT("FPAResearch_Stride3"), LOCTEXT("RStride3", "Stride Assist Mk.4"), LOCTEXT("RStride3F", "Motors in the hips and knees. Walk with Sprint Servos: 25 m/s."),
				{0, 3}, {TEXT("FPAResearch_Stride2")}, I::HeavyFrame, Fx(&E::WalkSpeed, 500.f) },

			// Jump Boosters Module
			{ T::Movement, TEXT("FPAResearch_Jump1"), LOCTEXT("RJump1", "Jump Boosters Mk.2"), LOCTEXT("RJump1F", "More thrust from the calf thrusters. With Jump Boosters you jump 3x as high."),
				{3, 1}, {TEXT("FPAResearch_Stride1")}, I::Stilts, Fx(&E::JumpHeight, 1.f) },
			{ T::Movement, TEXT("FPAResearch_Jump2"), LOCTEXT("RJump2", "Jump Boosters Mk.3"), LOCTEXT("RJump2F", "Wider nozzles. With Jump Boosters you jump 4x as high."),
				{3, 2}, {TEXT("FPAResearch_Jump1")}, I::Stilts, Fx(&E::JumpHeight, 1.f) },
			{ T::Movement, TEXT("FPAResearch_Jump3"), LOCTEXT("RJump3", "Jump Boosters Mk.4"), LOCTEXT("RJump3F", "Motor-assisted launch. With Jump Boosters you jump 5x as high."),
				{3, 3}, {TEXT("FPAResearch_Jump2")}, I::Stilts, Fx(&E::JumpHeight, 1.f) },

			// Fall Dampeners Module
			{ T::Protection, TEXT("FPAResearch_ShockAbsorbers"), LOCTEXT("RShockAbsorbers", "Fall Dampeners Mk.2"), LOCTEXT("RShockAbsorbersF", "Shock absorbers recover energy from the landing. Half the energy per landing."),
				{3, 0}, {}, I::Frame, Fx(&E::FallEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Fall3"), LOCTEXT("RFall3", "Fall Dampeners Mk.3"), LOCTEXT("RFall3F", "Gel-filled soles. A third of the energy per meter fallen."),
				{0, 2}, {TEXT("FPAResearch_ShockAbsorbers")}, I::Frame, Fx(&E::FallEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Fall4"), LOCTEXT("RFall4", "Fall Dampeners Mk.4"), LOCTEXT("RFall4F", "Landings charge the suit back up. A quarter of the energy per meter fallen."),
				{0, 3}, {TEXT("FPAResearch_Fall3")}, I::HeavyFrame, Fx(&E::FallEfficiency, 1.f) },

			// Armor Plating Module
			{ T::Protection, TEXT("FPAResearch_Plating"), LOCTEXT("RPlating", "Armor Plating Mk.2"), LOCTEXT("RPlatingF", "Steel and rubber layers. Each plate blocks 40% of damage, up to 70% in total."),
				{4, 1}, {TEXT("FPAResearch_ShockAbsorbers")}, I::Plate, Armor },
			{ T::Protection, TEXT("FPAResearch_Armor3"), LOCTEXT("RArmor3", "Armor Plating Mk.3"), LOCTEXT("RArmor3F", "Pipe-braced composite. Each plate blocks 60% of damage, up to 80% in total."),
				{4, 2}, {TEXT("FPAResearch_Plating")}, I::Plate, Armor },
			{ T::Protection, TEXT("FPAResearch_Armor4"), LOCTEXT("RArmor4", "Armor Plating Mk.4"), LOCTEXT("RArmor4F", "Heavy-frame plating. Each plate blocks 80% of damage, up to 90% in total."),
				{4, 3}, {TEXT("FPAResearch_Armor3")}, I::HeavyFrame, Armor },

			// Energy Shield Module
			{ T::Protection, TEXT("FPAResearch_ShieldEmitters"), LOCTEXT("RShieldEmitters", "Energy Shield Mk.2"), LOCTEXT("RShieldEmittersF", "A tighter field. Half the energy per point of damage."),
				{2, 1}, {TEXT("FPAResearch_ShockAbsorbers")}, I::Stator, Fx(&E::ShieldEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Shield3"), LOCTEXT("RShield3", "Energy Shield Mk.3"), LOCTEXT("RShield3F", "Stator-driven emitters. A third of the energy per point of damage."),
				{2, 2}, {TEXT("FPAResearch_ShieldEmitters")}, I::Stator, Fx(&E::ShieldEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Shield4"), LOCTEXT("RShield4", "Energy Shield Mk.4"), LOCTEXT("RShield4F", "Oscillator-locked field. A quarter of the energy per point of damage."),
				{2, 3}, {TEXT("FPAResearch_Shield3")}, I::Oscillator, Fx(&E::ShieldEfficiency, 1.f) },

			// Auto-Repair Module (needs both armor and shield finished)
			{ T::Protection, TEXT("FPAResearch_NanoRepair"), LOCTEXT("RNanoRepair", "Auto-Repair Mk.2"), LOCTEXT("RNanoRepairF", "Faster micro-injectors. Each Auto-Repair Module heals 2 health per second."),
				{6, 2}, {TEXT("FPAResearch_ShockAbsorbers")}, I::Inhaler, Fx(&E::RepairRateBoost, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Repair3"), LOCTEXT("RRepair3", "Auto-Repair Mk.3"), LOCTEXT("RRepair3F", "Circuit-timed doses. Each Auto-Repair Module heals 3 health per second."),
				{6, 3}, {TEXT("FPAResearch_NanoRepair")}, I::Inhaler, Fx(&E::RepairRateBoost, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Repair4"), LOCTEXT("RRepair4", "Auto-Repair Mk.4"), LOCTEXT("RRepair4F", "A field medic in a box. Each Auto-Repair Module heals 4 health per second."),
				{6, 4}, {TEXT("FPAResearch_Repair3")}, I::Inhaler, Fx(&E::RepairRateBoost, 1.f) },

			// Gas Filter Module
			{ T::Hazard, TEXT("FPAResearch_FilterEfficiency"), LOCTEXT("RFilterEfficiency", "Gas Filter Mk.2"), LOCTEXT("RFilterEfficiencyF", "Finer scrubbers. Half the energy while in gas."),
				{3, 0}, {}, I::Filter, Fx(&E::GasEfficiency, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Gas3"), LOCTEXT("RGas3", "Gas Filter Mk.3"), LOCTEXT("RGas3F", "Rubber-sealed intakes. A third of the energy while in gas."),
				{2, 1}, {TEXT("FPAResearch_FilterEfficiency")}, I::Filter, Fx(&E::GasEfficiency, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Gas4"), LOCTEXT("RGas4", "Gas Filter Mk.4"), LOCTEXT("RGas4F", "Self-cleaning filters. A quarter of the energy while in gas."),
				{2, 2}, {TEXT("FPAResearch_Gas3")}, I::Filter, Fx(&E::GasEfficiency, 1.f) },

			// Radiation Shielding Module
			{ T::Hazard, TEXT("FPAResearch_Radiation2"), LOCTEXT("RRadiation2", "Radiation Shielding Mk.2"), LOCTEXT("RRadiation2F", "A thicker lining. Half the energy while exposed."),
				{4, 1}, {TEXT("FPAResearch_FilterEfficiency")}, I::Iodine, Fx(&E::RadiationEfficiency, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Radiation3"), LOCTEXT("RRadiation3", "Radiation Shielding Mk.3"), LOCTEXT("RRadiation3F", "Layered plastic and iodine. A third of the energy while exposed."),
				{4, 2}, {TEXT("FPAResearch_Radiation2")}, I::Iodine, Fx(&E::RadiationEfficiency, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Radiation4"), LOCTEXT("RRadiation4", "Radiation Shielding Mk.4"), LOCTEXT("RRadiation4F", "A field that bends radiation away. A quarter of the energy while exposed."),
				{4, 3}, {TEXT("FPAResearch_Radiation3")}, I::Iodine, Fx(&E::RadiationEfficiency, 1.f) },
			// Mk.5 (Mk.4 for Power Management and Module Racks): the endgame step of every line
			{ T::Power, TEXT("FPAResearch_PowerCell4"), LOCTEXT("RPowerCell4", "Suit Power Cell Mk.5"), LOCTEXT("RPowerCell4F", "A cell built into every plate of the suit. With a Battery Cell Module installed, the suit's own cell holds 500 MJ."),
				{0, 4}, {TEXT("FPAResearch_PowerCell3")}, I::Battery, Fx(&E::BaseCapacity, 100.f) },
			{ T::Power, TEXT("FPAResearch_Charger4"), LOCTEXT("RCharger4", "Suit Charger Mk.5"), LOCTEXT("RCharger4F", "The suit drinks power from the air around it. With a Capacitor Module installed, the built-in charger gives 3.75 MJ/s."),
				{2, 4}, {TEXT("FPAResearch_Charger3")}, I::Oscillator, Fx(&E::BaseRecharge, 0.75f) },
			{ T::Power, TEXT("FPAResearch_Battery5"), LOCTEXT("RBattery5", "Battery Cell Mk.5"), LOCTEXT("RBattery5F", "Supercomputer-managed cells. Each Battery Cell Module holds 500 MJ."),
				{4, 4}, {TEXT("FPAResearch_Battery4")}, I::Battery, Fx(&E::BatteryBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Capacitor5"), LOCTEXT("RCapacitor5", "Capacitor Mk.5"), LOCTEXT("RCapacitor5F", "Superconducting coils. Each Capacitor Module adds 3.75 MJ/s."),
				{6, 5}, {TEXT("FPAResearch_Capacitor4")}, I::Connector, Fx(&E::CapacitorBoost, 1.f) },
			{ T::Power, TEXT("FPAResearch_Generator5"), LOCTEXT("RGenerator5", "Fuel Generator Mk.5"), LOCTEXT("RGenerator5F", "Turbine-assisted burner. Fuel Generator Module: 10 MJ/s, keeps 45% of the fuel's energy."),
				{1, 5}, {TEXT("FPAResearch_Generator4")}, I::Biofuel, Generator },
			{ T::Power, TEXT("FPAResearch_Efficiency4"), LOCTEXT("REfficiency4", "Power Management Mk.4"), LOCTEXT("REfficiency4F", "Every joule goes exactly where it's needed. Modules use 80% less energy."),
				{5, 5}, {TEXT("FPAResearch_Efficiency3")}, I::Computer, Fx(&E::EnergyCostReduction, 0.2f) },
			{ T::Power, TEXT("FPAResearch_Expansion4"), LOCTEXT("RExpansion4", "Module Rack Mk.4"), LOCTEXT("RExpansion4F", "A fused frame with room for one more."),
				{3, 5}, {TEXT("FPAResearch_Expansion3")}, I::HeavyFrame, Fx(&E::ExtraSlots, 1) },
			{ T::Movement, TEXT("FPAResearch_Stride4"), LOCTEXT("RStride4", "Stride Assist Mk.5"), LOCTEXT("RStride4F", "Turbo motors in every joint. Walk with Sprint Servos: 30 m/s."),
				{0, 4}, {TEXT("FPAResearch_Stride3")}, I::HeavyFrame, Fx(&E::WalkSpeed, 500.f) },
			{ T::Movement, TEXT("FPAResearch_Jump4"), LOCTEXT("RJump4", "Jump Boosters Mk.5"), LOCTEXT("RJump4F", "Practically flight. With Jump Boosters you jump 6x as high."),
				{3, 4}, {TEXT("FPAResearch_Jump3")}, I::Stilts, Fx(&E::JumpHeight, 1.f) },
			{ T::Movement, TEXT("FPAResearch_Sprint4"), LOCTEXT("RSprint4", "Sprint Servos Mk.5"), LOCTEXT("RSprint4F", "FICSIT will not insure this. Sprint with Sprint Servos: 60 m/s."),
				{6, 5}, {TEXT("FPAResearch_Sprint3")}, I::Motor, Fx(&E::SprintSpeed, 1000.f) },
			{ T::Protection, TEXT("FPAResearch_Fall5"), LOCTEXT("RFall5", "Fall Dampeners Mk.5"), LOCTEXT("RFall5F", "Land from anywhere. A fifth of the energy per meter fallen."),
				{0, 4}, {TEXT("FPAResearch_Fall4")}, I::HeavyFrame, Fx(&E::FallEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Shield5"), LOCTEXT("RShield5", "Energy Shield Mk.5"), LOCTEXT("RShield5F", "A field that barely notices a hit. A fifth of the energy per point of damage."),
				{2, 4}, {TEXT("FPAResearch_Shield4")}, I::Oscillator, Fx(&E::ShieldEfficiency, 1.f) },
			{ T::Protection, TEXT("FPAResearch_Armor5"), LOCTEXT("RArmor5", "Armor Plating Mk.5"), LOCTEXT("RArmor5F", "Fused-frame plating. One plate is all you need: 95% of damage blocked."),
				{4, 4}, {TEXT("FPAResearch_Armor4")}, I::HeavyFrame, Fx(&E::ArmorPerPlate, 0.2f) + Fx(&E::ArmorCap, 0.05f) },
			{ T::Protection, TEXT("FPAResearch_Repair5"), LOCTEXT("RRepair5", "Auto-Repair Mk.5"), LOCTEXT("RRepair5F", "You heal faster than most things can hurt you. Each Auto-Repair Module heals 5 health per second."),
				{6, 5}, {TEXT("FPAResearch_Repair4")}, I::Inhaler, Fx(&E::RepairRateBoost, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Gas5"), LOCTEXT("RGas5", "Gas Filter Mk.5"), LOCTEXT("RGas5F", "Breathe anywhere. A fifth of the energy while in gas."),
				{2, 3}, {TEXT("FPAResearch_Gas4")}, I::Filter, Fx(&E::GasEfficiency, 1.f) },
			{ T::Hazard, TEXT("FPAResearch_Radiation5"), LOCTEXT("RRadiation5", "Radiation Shielding Mk.5"), LOCTEXT("RRadiation5F", "Walk through a reactor hall. A fifth of the energy while exposed."),
				{4, 4}, {TEXT("FPAResearch_Radiation4")}, I::Iodine, Fx(&E::RadiationEfficiency, 1.f) },

			// Jetpack Thrusters Module (FICSIT Jetpack tree): fuel on the left, thrust straight below the root, refill on the right
			{ T::Jetpack, TEXT("FPAResearch_JetThrust2"), LOCTEXT("RJetThrust2", "Jetpack Thrusters Mk.2"), LOCTEXT("RJetThrust2F", "Hotter burners fed by the suit. With Jetpack Thrusters your Jetpack pushes 2x as hard, up and sideways."),
				{3, 0}, {}, I::Motor, Fx(&E::JetpackThrust, 0.5f) },
			{ T::Jetpack, TEXT("FPAResearch_JetThrust3"), LOCTEXT("RJetThrust3", "Jetpack Thrusters Mk.3"), LOCTEXT("RJetThrust3F", "Motor-driven fuel pumps. With Jetpack Thrusters your Jetpack pushes 2.5x as hard, up and sideways."),
				{3, 1}, {TEXT("FPAResearch_JetThrust2")}, I::Motor, Fx(&E::JetpackThrust, 0.5f) },
			{ T::Jetpack, TEXT("FPAResearch_JetThrust4"), LOCTEXT("RJetThrust4", "Jetpack Thrusters Mk.4"), LOCTEXT("RJetThrust4F", "Twin-stage nozzles. With Jetpack Thrusters your Jetpack pushes 3x as hard, up and sideways."),
				{3, 2}, {TEXT("FPAResearch_JetThrust3")}, I::Motor, Fx(&E::JetpackThrust, 0.5f) },
			{ T::Jetpack, TEXT("FPAResearch_JetThrust5"), LOCTEXT("RJetThrust5", "Jetpack Thrusters Mk.5"), LOCTEXT("RJetThrust5F", "Turbo-fed afterburners. With Jetpack Thrusters your Jetpack pushes 3.5x as hard, up and sideways."),
				{3, 3}, {TEXT("FPAResearch_JetThrust4")}, I::Motor, Fx(&E::JetpackThrust, 0.5f) },
			{ T::Jetpack, TEXT("FPAResearch_JetFuel2"), LOCTEXT("RJetFuel2", "Jetpack Fuel Injectors Mk.2"), LOCTEXT("RJetFuel2F", "Finer injectors. With Jetpack Thrusters your Jetpack burns half the fuel."),
				{0, 2}, {TEXT("FPAResearch_JetThrust2")}, I::Biofuel, Fx(&E::JetpackFuelEfficiency, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetFuel3"), LOCTEXT("RJetFuel3", "Jetpack Fuel Injectors Mk.3"), LOCTEXT("RJetFuel3F", "Pre-heated fuel lines. With Jetpack Thrusters your Jetpack burns a third of the fuel."),
				{0, 3}, {TEXT("FPAResearch_JetFuel2")}, I::Biofuel, Fx(&E::JetpackFuelEfficiency, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetFuel4"), LOCTEXT("RJetFuel4", "Jetpack Fuel Injectors Mk.4"), LOCTEXT("RJetFuel4F", "Computer-timed injection. With Jetpack Thrusters your Jetpack burns a quarter of the fuel."),
				{0, 4}, {TEXT("FPAResearch_JetFuel3")}, I::Biofuel, Fx(&E::JetpackFuelEfficiency, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetFuel5"), LOCTEXT("RJetFuel5", "Jetpack Fuel Injectors Mk.5"), LOCTEXT("RJetFuel5F", "Nearly every drop becomes thrust. With Jetpack Thrusters your Jetpack burns a fifth of the fuel."),
				{0, 5}, {TEXT("FPAResearch_JetFuel4")}, I::Biofuel, Fx(&E::JetpackFuelEfficiency, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetRefill2"), LOCTEXT("RJetRefill2", "Jetpack Refill Mk.2"), LOCTEXT("RJetRefill2F", "A wider feed from your inventory. With Jetpack Thrusters the tank refills 2x as fast."),
				{6, 2}, {TEXT("FPAResearch_JetThrust2")}, I::Battery, Fx(&E::JetpackRefill, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetRefill3"), LOCTEXT("RJetRefill3", "Jetpack Refill Mk.3"), LOCTEXT("RJetRefill3F", "A pump on the feed line. With Jetpack Thrusters the tank refills 3x as fast."),
				{6, 3}, {TEXT("FPAResearch_JetRefill2")}, I::Battery, Fx(&E::JetpackRefill, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetRefill4"), LOCTEXT("RJetRefill4", "Jetpack Refill Mk.4"), LOCTEXT("RJetRefill4F", "Pressurised refills. With Jetpack Thrusters the tank refills 4x as fast."),
				{6, 4}, {TEXT("FPAResearch_JetRefill3")}, I::Battery, Fx(&E::JetpackRefill, 1.f) },
			{ T::Jetpack, TEXT("FPAResearch_JetRefill5"), LOCTEXT("RJetRefill5", "Jetpack Refill Mk.5"), LOCTEXT("RJetRefill5F", "The tank is full before you land. With Jetpack Thrusters the tank refills 5x as fast."),
				{6, 5}, {TEXT("FPAResearch_JetRefill4")}, I::Battery, Fx(&E::JetpackRefill, 1.f) },

			// Hover Thrusters and Boost Jets Modules (FICSIT Flight tree, opens with the Mk.3 milestone): energy use on the left,
			// flying speed straight below the root, dash speed on the right
			{ T::Flight, TEXT("FPAResearch_HoverSpeed2"), LOCTEXT("RHoverSpeed2", "Hover Thrusters Mk.2"), LOCTEXT("RHoverSpeed2F", "Wider fans. With Hover Thrusters you fly 24 m/s, 40 m/s sprinting."),
				{3, 0}, {}, I::Motor, Fx(&E::HoverSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_HoverSpeed3"), LOCTEXT("RHoverSpeed3", "Hover Thrusters Mk.3"), LOCTEXT("RHoverSpeed3F", "Twin-stage fans. With Hover Thrusters you fly 30 m/s, 50 m/s sprinting."),
				{3, 1}, {TEXT("FPAResearch_HoverSpeed2")}, I::Motor, Fx(&E::HoverSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_HoverSpeed4"), LOCTEXT("RHoverSpeed4", "Hover Thrusters Mk.4"), LOCTEXT("RHoverSpeed4F", "Turbo-driven fans. With Hover Thrusters you fly 36 m/s, 60 m/s sprinting."),
				{3, 2}, {TEXT("FPAResearch_HoverSpeed3")}, I::Motor, Fx(&E::HoverSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_HoverSpeed5"), LOCTEXT("RHoverSpeed5", "Hover Thrusters Mk.5"), LOCTEXT("RHoverSpeed5F", "Faster than anything else on legs. With Hover Thrusters you fly 42 m/s, 70 m/s sprinting."),
				{3, 3}, {TEXT("FPAResearch_HoverSpeed4")}, I::Motor, Fx(&E::HoverSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_HoverEff2"), LOCTEXT("RHoverEff2", "Hover Efficiency Mk.2"), LOCTEXT("RHoverEff2F", "Lighter fan blades. Hover Thrusters use half the energy while you fly."),
				{0, 2}, {TEXT("FPAResearch_HoverSpeed2")}, I::Battery, Fx(&E::HoverEfficiency, 1.f) },
			{ T::Flight, TEXT("FPAResearch_HoverEff3"), LOCTEXT("RHoverEff3", "Hover Efficiency Mk.3"), LOCTEXT("RHoverEff3F", "Computer-trimmed thrust. Hover Thrusters use a third of the energy while you fly."),
				{0, 3}, {TEXT("FPAResearch_HoverEff2")}, I::Battery, Fx(&E::HoverEfficiency, 1.f) },
			{ T::Flight, TEXT("FPAResearch_HoverEff4"), LOCTEXT("RHoverEff4", "Hover Efficiency Mk.4"), LOCTEXT("RHoverEff4F", "The fans ride the updrafts. Hover Thrusters use a quarter of the energy while you fly."),
				{0, 4}, {TEXT("FPAResearch_HoverEff3")}, I::Battery, Fx(&E::HoverEfficiency, 1.f) },
			{ T::Flight, TEXT("FPAResearch_HoverEff5"), LOCTEXT("RHoverEff5", "Hover Efficiency Mk.5"), LOCTEXT("RHoverEff5F", "Flying costs less than sprinting. Hover Thrusters use a fifth of the energy while you fly."),
				{0, 5}, {TEXT("FPAResearch_HoverEff4")}, I::Battery, Fx(&E::HoverEfficiency, 1.f) },
			{ T::Flight, TEXT("FPAResearch_Boost2"), LOCTEXT("RBoost2", "Boost Jets Mk.2"), LOCTEXT("RBoost2F", "Hotter burners. Boost Jets dash at 40 m/s."),
				{6, 2}, {TEXT("FPAResearch_HoverSpeed2")}, I::Motor, Fx(&E::BoostSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_Boost3"), LOCTEXT("RBoost3", "Boost Jets Mk.3"), LOCTEXT("RBoost3F", "Twin nozzles on each jet. Boost Jets dash at 50 m/s."),
				{6, 3}, {TEXT("FPAResearch_Boost2")}, I::Motor, Fx(&E::BoostSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_Boost4"), LOCTEXT("RBoost4", "Boost Jets Mk.4"), LOCTEXT("RBoost4F", "Rocket-fuel afterburners. Boost Jets dash at 60 m/s."),
				{6, 4}, {TEXT("FPAResearch_Boost3")}, I::Motor, Fx(&E::BoostSpeed, 1000.f) },
			{ T::Flight, TEXT("FPAResearch_Boost5"), LOCTEXT("RBoost5", "Boost Jets Mk.5"), LOCTEXT("RBoost5F", "Blink and you missed it. Boost Jets dash at 70 m/s."),
				{6, 5}, {TEXT("FPAResearch_Boost4")}, I::Motor, Fx(&E::BoostSpeed, 1000.f) },
		};
		return Defs;
	}

	const FResearchDef* FindResearchDef(const UClass* Class)
	{
		const FString Name = Class ? Class->GetName() : FString();
		return GetResearchDefs().FindByPredicate([&Name](const FResearchDef& Def) { return Name == Def.ClassName; });
	}

	/** One upgrade line's research, Mk.2 first (each line runs straight down its MAM column, so by row). */
	TArray<FResearchDef> GetLineDefs(const TCHAR* LineKey)
	{
		TArray<FResearchDef> Line;
		for (const FResearchDef& Def : GetResearchDefs())
		{
			const TCHAR* Key = ResearchLineKey(Def.ClassName);
			if (Key && FCString::Strcmp(Key, LineKey) == 0)
			{
				Line.Add(Def);
			}
		}
		Line.Sort([](const FResearchDef& A, const FResearchDef& B) { return A.Coordinates.Y < B.Coordinates.Y; });
		return Line;
	}

	UClass* FindResearchClass(const TCHAR* ClassName)
	{
		return ClassName ? FindObject<UClass>(FTopLevelAssetPath(TEXT("/Script/FicsitPowerArmor"), ClassName)) : nullptr;
	}

	FText Percent(float Share)
	{
		return FText::AsNumber(FMath::RoundToInt(Share * 100.f));
	}

	/** One research cost tier: its time and a few part mixes, so neighbouring research doesn't all ask for the same parts. */
	struct FResearchCostTier
	{
		float Seconds;
		TArray<TArray<FResearchCost>> Mixes;
	};

	/** Early game to endgame. The deeper a research sits in its tree, the later the parts it costs. */
	const TArray<FResearchCostTier>& GetResearchCostTiers()
	{
		using namespace ResearchItems;
		static const TArray<FResearchCostTier> Tiers = {
			// 1: game Tier 2-3 parts
			{ 60.f,  { {{ReinforcedPlate, 50}, {Rotor, 30}}, {{ModularFrame, 15}, {Cable, 200}}, {{Rotor, 40}, {CopperSheet, 100}} } },
			// 2: Tier 3-4 (steel)
			{ 120.f, { {{SteelBeam, 100}, {SteelPipe, 100}}, {{EncasedBeam, 25}, {Stator, 30}}, {{Motor, 15}, {SteelPipe, 150}} } },
			// 3: Tier 5-6 (oil, computers)
			{ 180.f, { {{Plastic, 150}, {Rubber, 150}}, {{CircuitBoard, 50}, {Motor, 25}}, {{Computer, 15}, {HeavyFrame, 10}} } },
			// 4: Tier 7 (aluminum, control systems)
			{ 270.f, { {{Alclad, 150}, {AluminumCasing, 200}}, {{Supercomputer, 10}, {HeavyFrame, 25}}, {{Battery, 100}, {HighSpeedConnector, 30}} } },
			// 5: Tier 8, every Mk.5
			{ 360.f, { {{TurboMotor, 10}, {Supercomputer, 10}}, {{FusedFrame, 15}, {CoolingSystem, 40}}, {{FusedFrame, 10}, {Battery, 150}} } },
		};
		return Tiers;
	}

	/** Depth in half rows: odd columns sit half a row higher. */
	int32 ResearchHalfRow(FIntPoint Point)
	{
		return (Point.X % 2 != 0) ? 2 * Point.Y - 1 : 2 * Point.Y;
	}

	/**
	 * 0-based cost tier: how far down its tree the research sits, split evenly over the tiers. A Mk.3 is never below
	 * the second tier, a Mk.4 never below the third, and a Mk.5 is always the top tier, so upgrading the same module always costs more.
	 */
	int32 GetResearchCostTier(const FResearchDef& Def)
	{
		int32 Top = MAX_int32;
		int32 Bottom = MIN_int32;
		for (const FResearchDef& Other : GetResearchDefs())
		{
			if (Other.Tree == Def.Tree)
			{
				Top = FMath::Min(Top, ResearchHalfRow(Other.Coordinates));
				Bottom = FMath::Max(Bottom, ResearchHalfRow(Other.Coordinates));
			}
		}
		const int32 NumTiers = GetResearchCostTiers().Num();
		const float Depth = Bottom > Top ? float(ResearchHalfRow(Def.Coordinates) - Top) / float(Bottom - Top) : 0.f;
		int32 Tier = FMath::Min(FMath::FloorToInt(Depth * NumTiers), NumTiers - 1);
		// The Flight tree only opens at Tier 7 (Mk.3 milestone): it starts at the Tier 7 parts.
		if (Def.Tree == EFPAResearchTree::Flight)
		{
			Tier = FMath::Max(Tier, NumTiers - 2);
		}

		const FString Name = Def.Name.ToString();
		const int32 MkAt = Name.Find(TEXT("Mk."));
		if (MkAt != INDEX_NONE && MkAt + 3 < Name.Len() && FChar::IsDigit(Name[MkAt + 3]))
		{
			Tier = FMath::Max(Tier, int32(Name[MkAt + 3] - TEXT('2')));
			if (Name[MkAt + 3] >= TEXT('5'))
			{
				Tier = NumTiers - 1;  // Mk.5 is the endgame step: always the top tier
			}
		}
		return FMath::Clamp(Tier, 0, NumTiers - 1);
	}

	/** The parts a research costs: its tier's mixes, taken in turn down the table. */
	const TArray<FResearchCost>& GetResearchCost(const FResearchDef& Def)
	{
		const FResearchCostTier& Tier = GetResearchCostTiers()[GetResearchCostTier(Def)];
		const int32 Index = int32(&Def - GetResearchDefs().GetData());
		return Tier.Mixes[Index % Tier.Mixes.Num()];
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
	JumpHeight += Other.JumpHeight;
	FallEfficiency += Other.FallEfficiency;
	JetpackThrust += Other.JetpackThrust;
	JetpackFuelEfficiency += Other.JetpackFuelEfficiency;
	JetpackRefill += Other.JetpackRefill;
	HoverSpeed += Other.HoverSpeed;
	HoverEfficiency += Other.HoverEfficiency;
	BoostSpeed += Other.BoostSpeed;
	ArmorPerPlate += Other.ArmorPerPlate;
	ArmorCap += Other.ArmorCap;
	GasEfficiency += Other.GasEfficiency;
	RadiationEfficiency += Other.RadiationEfficiency;
	ShieldEfficiency += Other.ShieldEfficiency;
	RepairRateBoost += Other.RepairRateBoost;
	ExtraSlots += Other.ExtraSlots;
}

FText FFPAResearchEffect::Describe() const
{
	const FFPASettings::FShown& Shown = FFPASettings::GetShown();
	const float Charging = FFPASettings::Charging(Shown.EnergyLevel);
	const float SpeedShare = FFPASettings::SpeedShare(Shown.SpeedLevel);
	TArray<FText> Lines;
	auto Line = [&Lines](bool bHas, const FText& Text) { if (bHas) { Lines.Add(Text); } };
	Line(BaseCapacity > 0.f, FText::Format(LOCTEXT("EBaseCapacity", "+{0} MJ suit capacity (with a Battery Cell Module installed)"), FText::AsNumber(BaseCapacity)));
	Line(BaseRecharge > 0.f, FText::Format(LOCTEXT("EBaseRecharge", "+{0} MJ/s suit recharge (with a Capacitor Module installed)"), FText::AsNumber(FMath::RoundToInt(BaseRecharge * Charging * 100.f) / 100.f)));
	Line(EnergyCostReduction > 0.f, FText::Format(LOCTEXT("ECost", "All modules use {0}% less energy"), Percent(EnergyCostReduction)));
	Line(BatteryBoost > 0.f, FText::Format(LOCTEXT("EBattery", "Battery Cell Modules hold {0}% more"), Percent(BatteryBoost)));
	Line(CapacitorBoost > 0.f, FText::Format(LOCTEXT("ECapacitor", "Capacitor Modules charge {0}% faster"), Percent(CapacitorBoost)));
	Line(GeneratorRateBoost > 0.f, FText::Format(LOCTEXT("EGenRate", "Fuel Generator Modules charge {0}% faster"), Percent(GeneratorRateBoost)));
	Line(GeneratorEfficiency > 0.f, FText::Format(LOCTEXT("EGenEff", "Fuel Generator Modules keep {0}% more of each fuel's energy"), Percent(GeneratorEfficiency)));
	const FText NeedsModule = LOCTEXT("ENeedsModule", "with the module installed");
	auto MetersPerSecond = [](float CmPerSecond) { return FText::AsNumber(FMath::RoundToInt(CmPerSecond / 10.f) / 10.f); };
	Line(SprintSpeed > 0.f, FText::Format(LOCTEXT("ESprint", "Sprint Servos: +{0} m/s sprint speed {1}"), MetersPerSecond(SprintSpeed * SpeedShare), NeedsModule));
	Line(WalkSpeed > 0.f, FText::Format(LOCTEXT("EWalk", "Sprint Servos: +{0} m/s walking speed {1}"), MetersPerSecond(WalkSpeed * SpeedShare), NeedsModule));
	Line(JumpHeight > 0.f, FText::Format(LOCTEXT("EJump", "Jump Boosters: +{0}% of a normal jump's height {1}"), Percent(JumpHeight), NeedsModule));
	Line(FallEfficiency > 0.f, LOCTEXT("EFall", "Fall Dampeners: one more step of efficiency (Mk.2 = 1/2 the energy, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(JetpackThrust > 0.f, FText::Format(LOCTEXT("EJetThrust", "Jetpack Thrusters: +{0}% of the Jetpack's normal thrust, climb and sideways speed {1}"), Percent(JetpackThrust), NeedsModule));
	Line(JetpackFuelEfficiency > 0.f, LOCTEXT("EJetFuel", "Jetpack Thrusters: one more step of fuel efficiency (Mk.2 = 1/2 the fuel, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(JetpackRefill > 0.f, LOCTEXT("EJetRefill", "Jetpack Thrusters: the tank refills faster (Mk.2 = 2x, Mk.3 = 3x, Mk.4 = 4x, Mk.5 = 5x)"));
	Line(HoverSpeed > 0.f, FText::Format(LOCTEXT("EHoverSpeed", "Hover Thrusters: +{0} m/s flying speed sprinting (+{1} m/s otherwise) {2}"),
		MetersPerSecond(HoverSpeed * SpeedShare), MetersPerSecond(HoverSpeed * SpeedShare * FFPAContent::FlightCruiseShare), NeedsModule));
	Line(HoverEfficiency > 0.f, LOCTEXT("EHoverEff", "Hover Thrusters: one more step of efficiency while flying (Mk.2 = 1/2 the energy, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(BoostSpeed > 0.f, FText::Format(LOCTEXT("EBoost", "Boost Jets: +{0} m/s dash speed {1}"), MetersPerSecond(BoostSpeed), NeedsModule));
	Line(ArmorPerPlate > 0.f, FText::Format(LOCTEXT("EArmor", "Each Armor Plating Module blocks {0}% more damage"), Percent(ArmorPerPlate)));
	Line(ArmorCap > 0.f, FText::Format(LOCTEXT("EArmorCap", "Plating can block up to {0}% more in total"), Percent(ArmorCap)));
	Line(GasEfficiency > 0.f, LOCTEXT("EGas", "Gas Filter: one more step of efficiency (Mk.2 = 1/2 the energy, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(RadiationEfficiency > 0.f, LOCTEXT("ERadiation", "Radiation Shielding: one more step of efficiency (Mk.2 = 1/2 the energy, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(ShieldEfficiency > 0.f, LOCTEXT("EShield", "Energy Shield: one more step of efficiency (Mk.2 = 1/2 the energy, Mk.3 = 1/3, Mk.4 = 1/4, Mk.5 = 1/5)"));
	Line(RepairRateBoost > 0.f, FText::Format(LOCTEXT("ERepair", "Auto-Repair Modules heal {0}% faster (the module's own rate again)"), Percent(RepairRateBoost)));
	Line(ExtraSlots > 0, FText::Format(LOCTEXT("ESlots", "+{0} module {0}|plural(one=slot,other=slots)"), ExtraSlots));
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
	// The Tier 5 milestone opens up the rest of the suit's frame.
	if (Manager->IsSchematicPurchased(UFPASchematic_PowerArmorMk2::StaticClass()))
	{
		Total.ExtraSlots += FFPAContent::Mk2ExtraSlots;
		Total.bSuitMk2 = true;
	}
	// The Tier 7 milestone adds flight and the second row of slots.
	if (Manager->IsSchematicPurchased(UFPASchematic_PowerArmorMk3::StaticClass()))
	{
		Total.ExtraSlots += FFPAContent::Mk3ExtraSlots;
		Total.bSuitMk3 = true;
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
		mTimeToComplete = GetResearchCostTiers()[GetResearchCostTier(*Def)].Seconds;
		TreeCoordinates = Def->Coordinates;
		Tree = Def->Tree;
		Effect = Def->Effect;
	}
}

TArray<FFPAResearchEffect> UFPAResearchSchematic::GetLineSteps(const TCHAR* LineKey)
{
	TArray<FFPAResearchEffect> Steps;
	for (const FResearchDef& Def : GetLineDefs(LineKey))
	{
		Steps.Add(Def.Effect);
	}
	return Steps;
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
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Research %s: cost tier %d, %.0f s"), *mDisplayName.ToString(), GetResearchCostTier(*Def) + 1, mTimeToComplete);
	for (const FResearchCost& Cost : GetResearchCost(*Def))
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

	const TCHAR* IconKey = ResearchIconKey(Def->ClassName);
	UTexture2D* Icon = IconKey ? FFPAIcons::Get(IconKey) : LoadObject<UTexture2D>(nullptr, Def->Icon);
	KeepResearchObjectAlive(Icon);
	mSmallSchematicIcon = Icon;
	mSchematicIcon.SetResourceObject(Icon);
	mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);

	// One info-only reward card, its label saying what this Mk changes (the MAM shows no hover text for info-only cards;
	// a second card with the module's recipe was tried and looked out of place).
	mUnlocks.Reset();
	if (InfoUnlockClass)
	{
		UFGUnlock* Info = NewObject<UFGUnlock>(this, InfoUnlockClass);
		KeepResearchObjectAlive(Info);
		SetReflected(Info, TEXT("mUnlockIconBig"), TObjectPtr<UTexture2D>(Icon));
		SetReflected(Info, TEXT("mUnlockIconSmall"), TObjectPtr<UTexture2D>(Icon));
		mUnlocks.Add(Info);
	}
	RefreshText();

	mSchematicDependencies.Reset();
	if (Parents.Num() > 0)
	{
		UFPASchematicPurchasedDependency* Dependency = NewObject<UFPASchematicPurchasedDependency>(this);
		KeepResearchObjectAlive(Dependency);
		Dependency->SetSchematics(TArray<TSubclassOf<UFGSchematic>>(Parents));
		mSchematicDependencies.Add(Dependency);
	}
}

void UFPAResearchSchematic::RefreshText()
{
	const FResearchDef* Def = FindResearchDef(GetClass());
	if (!Def)
	{
		return;
	}
	const FText About = Def->Effect.Describe();
	mDescription = FText::Format(LOCTEXT("ResearchDesc", "{0}\n\n{1}\n\nWorks while you wear the FICSIT Exosuit and it has energy."), Def->Flavor, About);

	// What this Mk changes: its line's research before it, and with it.
	const TCHAR* LineKey = ResearchLineKey(Def->ClassName);
	FFPAResearchEffect Before;
	if (LineKey)
	{
		for (const FResearchDef& Other : GetLineDefs(LineKey))
		{
			if (Other.Coordinates.Y < Def->Coordinates.Y)
			{
				Before.Add(Other.Effect);
			}
		}
	}
	FFPAResearchEffect After = Before;
	After.Add(Def->Effect);
	const FText Changes = LineKey ? FFPAContent::GetUpgradeSummary(LineKey, Before, After) : FText::GetEmpty();
	for (UFGUnlock* Info : mUnlocks)
	{
		if (Info)
		{
			SetReflected(Info, TEXT("mUnlockName"), Changes.IsEmpty() ? mDisplayName : Changes);
			SetReflected(Info, TEXT("mUnlockDescription"), About);
		}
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

void UFPAResearchTreeBase::SetCategory(EFPAResearchTree InCategory)
{
	Category = InCategory;
	FText Name;
	FText About;
	switch (InCategory)
	{
	case EFPAResearchTree::Power:
		Name = LOCTEXT("TreePower", "FICSIT Power");
		About = LOCTEXT("TreePowerDesc", "The suit's own cell and charger, the Battery Cell, Capacitor and Fuel Generator Modules, Power Management and Module Racks.");
		break;
	case EFPAResearchTree::Movement:
		Name = LOCTEXT("TreeMovement", "FICSIT Movement");
		About = LOCTEXT("TreeMovementDesc", "Sprint and walking speed (Sprint Servos) and Jump Boosters.");
		break;
	case EFPAResearchTree::Protection:
		Name = LOCTEXT("TreeProtection", "FICSIT Protection");
		About = LOCTEXT("TreeProtectionDesc", "Armor Plating, the Energy Shield, Fall Dampeners and Auto-Repair.");
		break;
	case EFPAResearchTree::Hazard:
		Name = LOCTEXT("TreeHazard", "FICSIT Hazard Shielding");
		About = LOCTEXT("TreeHazardDesc", "The Gas Filter and Radiation Shielding Modules.");
		break;
	case EFPAResearchTree::Jetpack:
		Name = LOCTEXT("TreeJetpack", "FICSIT Jetpack");
		About = LOCTEXT("TreeJetpackDesc", "The Jetpack Thrusters Module: thrust (up and sideways), fuel use and refill speed for a Jetpack worn with the suit.");
		break;
	case EFPAResearchTree::Flight:
		Name = LOCTEXT("TreeFlight", "FICSIT Flight");
		About = LOCTEXT("TreeFlightDesc", "The Hover Thrusters Module's flying speed and energy use, and the Boost Jets Module's dash speed.");
		break;
	}
	mPreUnlockDisplayName = Name;
	mDisplayName = Name;
	mPreUnlockDescription = InCategory == EFPAResearchTree::Flight
		? LOCTEXT("TreePreDescFlight", "Complete the FICSIT Exosuit Mk.3 milestone (HUB, Tier 7) to research upgrades for the suit's flight modules.")
		: LOCTEXT("TreePreDesc", "Complete the FICSIT Exosuit milestone in the HUB to research upgrades for the suit.");
	mPostUnlockDescription = FText::Format(LOCTEXT("TreePostDesc", "Upgrades for the FICSIT Exosuit: {0}\nEach module is Mk.1; every Mk.2-5 adds its strength again."), About);
}

const TArray<TSubclassOf<UFPAResearchTreeBase>>& UFPAResearchTreeBase::GetAll()
{
	static const TArray<TSubclassOf<UFPAResearchTreeBase>> All = {
		UFPAResearchTree_PowerArmor::StaticClass(),
		UFPAResearchTree_Movement::StaticClass(),
		UFPAResearchTree_Protection::StaticClass(),
		UFPAResearchTree_Hazard::StaticClass(),
		UFPAResearchTree_Jetpack::StaticClass(),
		UFPAResearchTree_Flight::StaticClass(),
	};
	return All;
}

UFPAResearchTree_PowerArmor::UFPAResearchTree_PowerArmor()
{
	SetCategory(EFPAResearchTree::Power);
}

UFPAResearchTree_Movement::UFPAResearchTree_Movement()
{
	SetCategory(EFPAResearchTree::Movement);
}

UFPAResearchTree_Protection::UFPAResearchTree_Protection()
{
	SetCategory(EFPAResearchTree::Protection);
}

UFPAResearchTree_Hazard::UFPAResearchTree_Hazard()
{
	SetCategory(EFPAResearchTree::Hazard);
}

UFPAResearchTree_Jetpack::UFPAResearchTree_Jetpack()
{
	SetCategory(EFPAResearchTree::Jetpack);
}

UFPAResearchTree_Flight::UFPAResearchTree_Flight()
{
	SetCategory(EFPAResearchTree::Flight);
}

void UFPAResearchTreeBase::BuildNodes(UClass* NodeClass, TSubclassOf<UFGSchematic> UnlockedBy)
{
	const TCHAR* IconKey = FFPAIcons::SuitCell;
	switch (Category)
	{
	case EFPAResearchTree::Power: IconKey = FFPAIcons::SuitCell; break;
	case EFPAResearchTree::Movement: IconKey = FFPAIcons::SprintServos; break;
	case EFPAResearchTree::Protection: IconKey = FFPAIcons::EnergyShield; break;
	case EFPAResearchTree::Hazard: IconKey = FFPAIcons::GasFilter; break;
	case EFPAResearchTree::Jetpack: IconKey = FFPAIcons::JetpackThrusters; break;
	case EFPAResearchTree::Flight: IconKey = FFPAIcons::HoverThrusters; break;
	}
	UTexture2D* Icon = FFPAIcons::Get(IconKey);
	KeepResearchObjectAlive(Icon);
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
		if (Defaults->Tree != Category)
		{
			continue;
		}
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

	// Hidden nodes, as vanilla trees do: a node shows as a question mark ("Node unavailable") until one of the nodes
	// in its UnhiddenBy list is researched, and each of those lists it in NodesToUnhide. Here that's its parents.
	FArrayProperty* UnhideProp = CastField<FArrayProperty>(FindResearchField(DataStruct, TEXT("NodesToUnhide")));
	FArrayProperty* UnhiddenByProp = CastField<FArrayProperty>(FindResearchField(DataStruct, TEXT("UnhiddenBy")));
	if (!UnhideProp || !UnhiddenByProp || !CastField<FStructProperty>(UnhideProp->Inner) || !CastField<FStructProperty>(UnhiddenByProp->Inner))
	{
		const FProperty* Unhide = FindResearchField(DataStruct, TEXT("NodesToUnhide"));
		const FProperty* UnhiddenBy = FindResearchField(DataStruct, TEXT("UnhiddenBy"));
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("MAM hidden nodes not set up: NodesToUnhide is %s, UnhiddenBy is %s"),
			Unhide ? *Unhide->GetCPPType() : TEXT("missing"), UnhiddenBy ? *UnhiddenBy->GetCPPType() : TEXT("missing"));
	}
	else
	{
		for (const TPair<UClass*, void*>& Entry : DataByResearch)
		{
			const UFPAResearchSchematic* Child = Entry.Key->GetDefaultObject<UFPAResearchSchematic>();
			for (const TSubclassOf<UFPAResearchSchematic>& Parent : Child->Parents)
			{
				void** ParentData = DataByResearch.Find(Parent.Get());
				if (ParentData)
				{
					AddGridPoint(UnhiddenByProp, Entry.Value, Parent->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates);
					AddGridPoint(UnhideProp, *ParentData, Child->TreeCoordinates);
				}
			}
		}
	}

	// Roads: each parent lists its children, with the cells the connecting line walks through, as the vanilla trees do:
	// every step goes to a neighbouring cell (one row straight down, or diagonally into the next column, remembering
	// odd columns sit half a row higher), the parent itself is left out, and the last cell is the child.
	TSet<FIntPoint> NodeCells;
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		if (Research->GetDefaultObject<UFPAResearchSchematic>()->Tree == Category)
		{
			NodeCells.Add(Research->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates);
		}
	}
	if (RoadsProp)
	{
		const FStructProperty* KeyProp = CastField<FStructProperty>(RoadsProp->KeyProp);
		const FStructProperty* RoadProp = CastField<FStructProperty>(RoadsProp->ValueProp);
		FArrayProperty* PointsProp = RoadProp ? CastField<FArrayProperty>(FindResearchField(RoadProp->Struct, TEXT("Points"))) : nullptr;
		for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
		{
			const UFPAResearchSchematic* Child = Research->GetDefaultObject<UFPAResearchSchematic>();
			if (Child->Tree != Category)
			{
				continue;
			}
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
					const TArray<FIntPoint> Path = WalkRoad(From, Child->TreeCoordinates);
					for (int32 Step = 0; Step < Path.Num(); ++Step)
					{
						if (Step < Path.Num() - 1 && NodeCells.Contains(Path[Step]))
						{
							UE_LOG(LogFicsitPowerArmor, Warning, TEXT("MAM road to %s passes through the node at (%d,%d)"),
								*Research->GetName(), Path[Step].X, Path[Step].Y);
						}
						AddGridPoint(PointsProp, Map.GetValuePtr(Index), Path[Step]);
					}
				}
				Map.Rehash();
			}
		}
	}
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("MAM research tree %s built with %d nodes"), *mDisplayName.ToString(), mNodes.Num());
}


#undef LOCTEXT_NAMESPACE
