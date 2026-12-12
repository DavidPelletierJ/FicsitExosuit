#include "FPAPowerArmor.h"
#include "FPAContent.h"
#include "FPAHudWidget.h"
#include "FPAModuleScreen.h"
#include "FPASettings.h"
#include "FicsitPowerArmorModule.h"
#include "FGCharacterPlayer.h"
#include "FGCharacterMovementComponent.h"
#include "FGJumpingStilts.h"
#include "FGInventoryComponent.h"
#include "FGDynamicStruct.h"
#include "FGHealthComponent.h"
#include "DamageTypes/FGDamageType.h"
#include "FPAResearch.h"
#include "Net/UnrealNetwork.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Patching/NativeHookManager.h"
#include "FGInputLibrary.h"
#include "InputAction.h"
#include "Equipment/FGJetPack.h"
#include "FGJetPackFuelParameters.h"
#include "FGPlayerState.h"
#include "Buildables/FGBuildableWire.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerCircuit.h"
#include "EngineUtils.h"

namespace
{
	/** Distance from a point to a power line, as a straight line between its ends. Negative if it isn't connected at both. */
	float GetDistanceToWire(const AFGBuildableWire* Wire, const FVector& Point)
	{
		const UFGCircuitConnectionComponent* First = Wire->GetConnection(0);
		const UFGCircuitConnectionComponent* Second = Wire->GetConnection(1);
		return First && Second ? FMath::PointDistToSegment(Point, First->GetComponentLocation(), Second->GetComponentLocation()) : -1.f;
	}

	/** Whether a line belongs to a power grid that is up: it has power (or charged batteries) and its fuse hasn't blown. */
	bool IsWirePowered(const AFGBuildableWire* Wire)
	{
		const UFGPowerConnectionComponent* Connection = Cast<UFGPowerConnectionComponent>(Wire->GetConnection(0));
		UFGPowerCircuit* Circuit = Connection ? Connection->GetPowerCircuit() : nullptr;
		return Circuit && !Circuit->IsFuseTriggered() && (Circuit->HasPower() || Circuit->GetBatterySumPowerStore() > 0.f);
	}
}

AFPAPowerArmor::AFPAPowerArmor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	mEquipmentSlot = EEquipmentSlot::ES_BODY;
	ModuleScreenKey = EKeys::K;
	ThirdPersonKey = EKeys::L;
	BoostKey = EKeys::LeftAlt;
	// Ask the character to route incoming damage through AdjustDamage (fall damage, later the protection modules).
	mHave_AdjustDamage = true;

	// Every frame: the module key is polled, and a short tap must not be missed.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void AFPAPowerArmor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPAPowerArmor, Energy);
	DOREPLIFETIME(AFPAPowerArmor, Modules);
	DOREPLIFETIME(AFPAPowerArmor, BurningFuel);
	DOREPLIFETIME(AFPAPowerArmor, bFuelChoiceMade);
	DOREPLIFETIME(AFPAPowerArmor, EnabledFuels);
	DOREPLIFETIME(AFPAPowerArmor, bOnGridPower);
	DOREPLIFETIME(AFPAPowerArmor, EnergyLevel);
}

const FFPAResearchEffect& AFPAPowerArmor::GetResearch() const
{
	// Looked up at most once a second: research only changes when the MAM finishes one.
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (ResearchCacheTime < 0.0 || Now - ResearchCacheTime >= 1.0 || Now < ResearchCacheTime)
	{
		CachedResearch = FFPAResearchEffect::GetPurchased(this);
		ResearchCacheTime = Now;

		// One line whenever the purchased research changes, to check upgrades from the log.
		const FFPAResearchEffect& R = CachedResearch;
		const FString Summary = FString::Printf(
			TEXT("suit cell +%.0f MJ, suit charger +%.2f, battery +%.0f%%, capacitor +%.0f%%, generator +%.0f%% rate +%.0f%% fuel, power mgmt -%.0f%%, ")
			TEXT("sprint +%.0f, walk +%.0f, jump +%.1f, fall eff +%.0f, armor +%.0f%%/plate cap +%.0f%%, shield eff +%.0f, repair +%.0f%%, ")
			TEXT("gas eff +%.0f, radiation eff +%.0f, slots +%d, jetpack thrust +%.0f%% fuel eff +%.0f refill +%.0f, ")
			TEXT("hover speed +%.0f eff +%.0f, boost +%.0f, Mk.2 %d, Mk.3 %d"),
			R.BaseCapacity, R.BaseRecharge, R.BatteryBoost * 100.f, R.CapacitorBoost * 100.f, R.GeneratorRateBoost * 100.f, R.GeneratorEfficiency * 100.f,
			R.EnergyCostReduction * 100.f, R.SprintSpeed, R.WalkSpeed, R.JumpHeight, R.FallEfficiency, R.ArmorPerPlate * 100.f,
			R.ArmorCap * 100.f, R.ShieldEfficiency, R.RepairRateBoost * 100.f, R.GasEfficiency, R.RadiationEfficiency, R.ExtraSlots,
			R.JetpackThrust * 100.f, R.JetpackFuelEfficiency, R.JetpackRefill, R.HoverSpeed, R.HoverEfficiency, R.BoostSpeed,
			R.bSuitMk2 ? 1 : 0, R.bSuitMk3 ? 1 : 0);
		if (Summary != LoggedResearch)
		{
			LoggedResearch = Summary;
			UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("%s research seen by the suit: %s"), HasAuthority() ? TEXT("Server") : TEXT("Client"), *Summary);
		}
	}
	return CachedResearch;
}

int32 AFPAPowerArmor::GetNumSlots() const
{
	return FMath::Max(NumModuleSlots + GetResearch().ExtraSlots, 0);
}

bool AFPAPowerArmor::HasFreeSlot() const
{
	return FindFreeSlot() != INDEX_NONE;
}

int32 AFPAPowerArmor::FindFreeSlot() const
{
	const int32 Count = FMath::Min(Modules.Num(), GetNumSlots());
	for (int32 Slot = 0; Slot < Count; ++Slot)
	{
		if (!Modules[Slot])
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

FFPASuitStats AFPAPowerArmor::GetStats() const
{
	const FFPAResearchEffect& Research = GetResearch();
	float ModuleCapacity = 0.f;
	float ModuleRecharge = 0.f;
	float PlatingReduction = 0.f;

	FFPASuitStats Stats;
	for (const TSubclassOf<UFPAModuleDescriptor>& Module : Modules)
	{
		if (const UFPAModuleDescriptor* Defaults = Module ? Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr)
		{
			ModuleCapacity += Defaults->CapacityBonus;
			ModuleRecharge += Defaults->RechargeBonus;
			Stats.Drain += Defaults->PassiveDrain;
			Stats.GeneratorRate += Defaults->GeneratorRate;
			// Movement modules don't stack: a second copy adds nothing, so keep the best one.
			Stats.SprintSpeedAdd = FMath::Max(Stats.SprintSpeedAdd, Defaults->SprintSpeedAdd);
			Stats.WalkSpeedAdd = FMath::Max(Stats.WalkSpeedAdd, Defaults->WalkSpeedAdd);
			Stats.DrainWhileSprinting = FMath::Max(Stats.DrainWhileSprinting, Defaults->DrainWhileSprinting);
			Stats.JumpHeightBonus = FMath::Max(Stats.JumpHeightBonus, Defaults->JumpHeightBonus);
			Stats.EnergyPerJump = FMath::Max(Stats.EnergyPerJump, Defaults->EnergyPerJump);
			Stats.JetpackThrustBonus = FMath::Max(Stats.JetpackThrustBonus, Defaults->JetpackThrustBonus);
			Stats.DrainWhileThrusting = FMath::Max(Stats.DrainWhileThrusting, Defaults->DrainWhileThrusting);
			Stats.FlightSpeed = FMath::Max(Stats.FlightSpeed, Defaults->FlightSpeed);
			Stats.DrainWhileFlying = FMath::Max(Stats.DrainWhileFlying, Defaults->DrainWhileFlying);
			Stats.BoostSpeed = FMath::Max(Stats.BoostSpeed, Defaults->BoostSpeed);
			Stats.EnergyPerBoost = FMath::Max(Stats.EnergyPerBoost, Defaults->EnergyPerBoost);
			Stats.bPreventsFallDamage |= Defaults->bPreventsFallDamage;
			Stats.EnergyPerFallMeter = Defaults->bPreventsFallDamage
				? FMath::Max(Stats.EnergyPerFallMeter, Defaults->EnergyPerFallMeter) : Stats.EnergyPerFallMeter;
			if (Defaults->DamageReduction > 0.f)
			{
				PlatingReduction += Defaults->DamageReduction + Research.ArmorPerPlate;
			}
			// A second filter or shield adds nothing: keep the cheapest one's cost.
			auto Cheapest = [](bool bHave, float Current, float Candidate) { return bHave ? FMath::Min(Current, Candidate) : Candidate; };
			if (Defaults->bBlocksGas)
			{
				Stats.GasDrain = Cheapest(Stats.bBlocksGas, Stats.GasDrain, Defaults->HazardDrain);
				Stats.bBlocksGas = true;
			}
			if (Defaults->bBlocksRadiation)
			{
				Stats.RadiationDrain = Cheapest(Stats.bBlocksRadiation, Stats.RadiationDrain, Defaults->HazardDrain);
				Stats.bBlocksRadiation = true;
			}
			if (Defaults->ShieldEnergyPerDamage > 0.f)
			{
				Stats.ShieldEnergyPerDamage = Cheapest(Stats.ShieldEnergyPerDamage > 0.f, Stats.ShieldEnergyPerDamage, Defaults->ShieldEnergyPerDamage);
			}
			if (Defaults->RepairRate > 0.f)
			{
				Stats.EnergyPerHealthRepaired = Stats.RepairRate > 0.f
					? FMath::Max(Stats.EnergyPerHealthRepaired, Defaults->EnergyPerHealthRepaired) : Defaults->EnergyPerHealthRepaired;
				Stats.RepairRate += Defaults->RepairRate;
			}
		}
	}

	// Power: the suit's own cell and charger, plus modules, each with their research.
	// Suit Power Cell and Suit Charger research upgrade the suit's own cell and charger, but only while a Battery Cell
	// or a Capacitor is installed (the user's call: suit-wide without the module was too strong).
	const float CellResearch = ModuleCapacity > 0.f ? Research.BaseCapacity : 0.f;
	const float ChargerResearch = ModuleRecharge > 0.f ? Research.BaseRecharge : 0.f;
	Stats.MaxEnergy = FMath::Max(BaseMaxEnergy + CellResearch + ModuleCapacity * (1.f + Research.BatteryBoost), 0.f);
	const float Charging = FFPASettings::Charging(EnergyLevel);
	Stats.RechargeRate = (BaseRechargeRate + ChargerResearch + ModuleRecharge * (1.f + Research.CapacitorBoost)) * Charging;
	Stats.GeneratorRate *= (1.f + Research.GeneratorRateBoost) * Charging;
	Stats.GeneratorEfficiency = FFPAContent::GeneratorEfficiency + Research.GeneratorEfficiency;

	// Movement: each upgrade line improves its module, so it needs the module installed.
	if (Stats.SprintSpeedAdd > 0.f)
	{
		Stats.SprintSpeedAdd += Research.SprintSpeed;
	}
	if (Stats.WalkSpeedAdd > 0.f)
	{
		Stats.WalkSpeedAdd += Research.WalkSpeed;
	}
	if (Stats.JumpHeightBonus > 0.f)
	{
		Stats.JumpHeightBonus += Research.JumpHeight;
	}
	if (Stats.JetpackThrustBonus > 0.f)
	{
		Stats.JetpackThrustBonus += Research.JetpackThrust;
		Stats.JetpackFuelFactor = 1.f / (1.f + FMath::Max(Research.JetpackFuelEfficiency, 0.f));
		Stats.JetpackRefillFactor = 1.f + FMath::Max(Research.JetpackRefill, 0.f);
	}
	if (Stats.FlightSpeed > 0.f)
	{
		Stats.FlightSpeed += Research.HoverSpeed;
	}
	if (Stats.BoostSpeed > 0.f)
	{
		Stats.BoostSpeed += Research.BoostSpeed;
	}
	// The wearer's speed setting. Jumps, the Jetpack and dashes are left alone.
	Stats.SprintSpeedAdd *= FFPASettings::SpeedShare(SpeedLevel);
	Stats.WalkSpeedAdd *= FFPASettings::SpeedShare(SpeedLevel);
	Stats.FlightSpeed = FFPASettings::FlightSpeed(Stats.FlightSpeed, SpeedLevel);

	// Protection.
	Stats.DamageReduction = FMath::Clamp(PlatingReduction, 0.f, FFPAContent::MaxDamageReduction + Research.ArmorCap);
	Stats.RepairRate *= 1.f + Research.RepairRateBoost;

	// Energy use: every module gets the general reduction and the energy difficulty; protection upgrades make their
	// module 2x, 3x, 4x as efficient.
	const float General = (1.f - FMath::Clamp(Research.EnergyCostReduction, 0.f, 0.9f)) * FFPASettings::EnergyUse(EnergyLevel);
	auto Efficient = [](float Efficiency) { return 1.f / (1.f + FMath::Max(Efficiency, 0.f)); };
	Stats.Drain *= General;
	Stats.DrainWhileSprinting *= General;
	Stats.EnergyPerJump *= General;
	Stats.DrainWhileThrusting *= General;
	Stats.DrainWhileFlying *= General * Efficient(Research.HoverEfficiency);
	Stats.EnergyPerBoost *= General;
	Stats.EnergyPerFallMeter *= General * Efficient(Research.FallEfficiency);
	Stats.GasDrain *= General * Efficient(Research.GasEfficiency);
	Stats.RadiationDrain *= General * Efficient(Research.RadiationEfficiency);
	Stats.ShieldEnergyPerDamage *= General * Efficient(Research.ShieldEfficiency);
	Stats.EnergyPerHealthRepaired *= General;

	Stats.NumSlots = GetNumSlots();
	return Stats;
}

void AFPAPowerArmor::NormalizeSlots()
{
	// Never drop an installed module: if there are fewer slots now, the extra ones stay until taken out.
	int32 Wanted = GetNumSlots();
	for (int32 Slot = Modules.Num() - 1; Slot >= Wanted; --Slot)
	{
		if (Modules[Slot])
		{
			Wanted = Slot + 1;
			break;
		}
	}
	Modules.SetNum(Wanted);
}

void AFPAPowerArmor::UpdateSettings()
{
	const FFPASettings& Settings = FFPASettings::Get();
	if (HasAuthority())
	{
		EnergyLevel = Settings.EnergyLevel;
	}
	if (IsEquipped() && IsLocalInstigator() && SpeedLevel != Settings.SpeedLevel)
	{
		SpeedLevel = Settings.SpeedLevel;
		if (!HasAuthority())
		{
			Server_SetSpeedLevel(SpeedLevel);
		}
	}
}

void AFPAPowerArmor::Server_SetSpeedLevel_Implementation(int32 Level)
{
	SpeedLevel = FFPASettings::Clamp(Level);
}

void AFPAPowerArmor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSettings();
	UpdateSuitTint(IsEquipped());

	const FFPASuitStats Stats = GetStats();

	if (HasAuthority() && Modules.Num() < Stats.NumSlots)
	{
		NormalizeSlots();
	}

	if (HasAuthority() && IsEquipped())
	{
		// Track the highest point of the current fall (jumps included), for the Fall Dampeners' cost on landing. It's
		// only reset when the next fall starts, so the landing's damage still sees it whatever order things tick in.
		const UFGCharacterMovementComponent* Movement = GetWearerMovement();
		if (const AFGCharacterPlayer* Wearer = Movement ? GetInstigatorCharacter() : nullptr)
		{
			const float Z = Wearer->GetActorLocation().Z;
			const bool bFalling = Movement->IsFalling();
			FallApexZ = bFalling && bWasFalling ? FMath::Max(FallApexZ, Z) : (bFalling ? Z : FallApexZ);
			bWasFalling = bFalling;
		}

		UpdateWearerMoveTrust(false);
		UpdateGridPower(Stats);
		TickEnergy(DeltaSeconds, Stats);
		TickRepair(DeltaSeconds, Stats);

		// One line every few seconds while the protection modules are doing something, to check them from the log.
		TimeSinceReport += DeltaSeconds;
		if (TimeSinceReport >= 5.f)
		{
			TimeSinceReport = 0.f;
			if (ReportArmor + ReportGas + ReportRadiation + ReportShield + ReportRepair > 0.f)
			{
				UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Protection (last 5 s): plating %.1f, gas %.1f, radiation %.1f, shield %.1f blocked; repaired %.1f; energy %.1f MJ"),
					ReportArmor, ReportGas, ReportRadiation, ReportShield, ReportRepair, Energy);
				ReportArmor = ReportGas = ReportRadiation = ReportShield = ReportRepair = 0.f;
			}
		}

		TimeSinceFlush += DeltaSeconds;
		if (TimeSinceFlush >= 10.f)
		{
			TimeSinceFlush = 0.f;
			FlushItemState();
		}
	}

	// Powered modules switch off at empty and back on once a little energy has built up, so they don't flicker
	// on and off every frame while the recharge barely keeps up.
	if (Energy <= 0.01f)
	{
		bModulesOnline = false;
	}
	else if (Energy >= 5.f || Energy >= Stats.MaxEnergy - 0.01f)
	{
		bModulesOnline = true;
	}
	if (IsEquipped() && bModulesOnline != bLoggedOnline)
	{
		bLoggedOnline = bModulesOnline;
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Modules %s (energy %.1f / %.1f MJ, recharge %.2f MJ/s, sprint +%.0f, walk +%.0f, jump +%.1f)"),
			bModulesOnline ? TEXT("online") : TEXT("offline"), Energy, Stats.MaxEnergy, Stats.RechargeRate,
			Stats.SprintSpeedAdd, Stats.WalkSpeedAdd, Stats.JumpHeightBonus);
	}

	// Movement is simulated on the server and predicted by the wearer's client: both must apply the same bonuses.
	if (HasAuthority() || IsLocalInstigator())
	{
		UpdateFlight(Stats);
		if (bModulesOnline || !bOnGridPower)
		{
			ApplyMovementBonuses(IsEquipped() && bModulesOnline, Stats);
		}
		else
		{
			// Empty cell next to a power line: the grid runs the Hover Thrusters, and nothing else.
			FFPASuitStats FlightOnly;
			FlightOnly.FlightSpeed = Stats.FlightSpeed;
			ApplyMovementBonuses(IsEquipped(), FlightOnly);
		}
	}

	UpdateLocalUi();
}

void AFPAPowerArmor::TickEnergy(float DeltaSeconds, const FFPASuitStats& Stats)
{
	float Drain = Stats.Drain;
	if (const UFGCharacterMovementComponent* Movement = GetWearerMovement())
	{
		const bool bFlying = Movement->MovementMode == MOVE_Flying;
		if (Movement->GetIsSprinting() && !bFlying)
		{
			Drain += Stats.DrainWhileSprinting;
		}
		// Hover Thrusters pay for every second in the air, unless a power line nearby runs them (or the player has the
		// game's own Flying Mode, which is free).
		if (bFlying && Stats.DrainWhileFlying > 0.f && !bOnGridPower && !HasGameFlightMode(GetInstigatorCharacter()))
		{
			Drain += Stats.DrainWhileFlying;
		}
		if (Stats.DrainWhileThrusting > 0.f)
		{
			const AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
			const AFGJetPack* Jetpack = Wearer ? Cast<AFGJetPack>(Wearer->GetEquipmentInSlot(EEquipmentSlot::ES_BACK)) : nullptr;
			if (Jetpack && Jetpack->IsThrusting())
			{
				Drain += Stats.DrainWhileThrusting;
			}
		}
		// Jump Boosters charge once per jump: the movement component stamps the time of each jump.
		if (Movement->mLastJumpTimeStamp != LastSeenJumpTime)
		{
			if (LastSeenJumpTime >= 0.f && Stats.EnergyPerJump > 0.f)
			{
				Energy -= Stats.EnergyPerJump;
			}
			LastSeenJumpTime = Movement->mLastJumpTimeStamp;
		}
	}

	// Gas Filter and Radiation Shielding: a drain per second while they are blocking something, 1x in light exposure
	// up to HeavyExposureFactor x in heavy exposure. Exposure is the damage blocked lately, decaying over ExposureTime s
	// (so Exposure / ExposureTime is about the damage per second). A hit within the last ExposureTime seconds keeps it running.
	constexpr float ExposureTime = 2.f;
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const float Decay = FMath::Exp(-DeltaSeconds / ExposureTime);
	GasExposure *= Decay;
	RadiationExposure *= Decay;
	auto HazardDrain = [Now, ExposureTime](float Rate, float Exposure, float LastHit)
	{
		if (Rate <= 0.f || Now - LastHit > ExposureTime)
		{
			return 0.f;
		}
		const float Heavy = FMath::Clamp(Exposure / ExposureTime / FFPAContent::HeavyExposureDamageRate, 0.f, 1.f);
		return Rate * (1.f + (FFPAContent::HeavyExposureFactor - 1.f) * Heavy);
	};
	Drain += HazardDrain(Stats.GasDrain, GasExposure, LastGasTime);
	Drain += HazardDrain(Stats.RadiationDrain, RadiationExposure, LastRadiationTime);

	Energy += (Stats.RechargeRate - Drain) * DeltaSeconds;
	Energy = FMath::Clamp(Energy, 0.f, Stats.MaxEnergy);
	Energy += RunGenerator(DeltaSeconds, Stats.GeneratorRate, Stats.GeneratorEfficiency, Stats.MaxEnergy - Energy);
}

float AFPAPowerArmor::RunGenerator(float DeltaSeconds, float Rate, float Efficiency, float Room)
{
	if (Rate <= 0.f || Room <= 0.001f)
	{
		BurningFuel = FuelBuffer > 0.f ? BurningFuel : nullptr;
		return 0.f;
	}
	if (FuelBuffer <= 0.f)
	{
		BurningFuel = nullptr;
		AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
		UFGInventoryComponent* Inventory = Wearer ? Wearer->GetInventory() : nullptr;
		if (!Inventory)
		{
			return 0.f;
		}
		for (const TSubclassOf<UFGItemDescriptor>& Fuel : FFPAContent::GetGeneratorFuels())
		{
			if (IsFuelEnabled(Fuel) && Inventory->HasItems(Fuel, 1))
			{
				Inventory->Remove(Fuel, 1);
				FuelBuffer = UFGItemDescriptor::GetEnergyValue(Fuel) * Efficiency;
				BurningFuel = Fuel;
				break;
			}
		}
		if (FuelBuffer <= 0.f)
		{
			return 0.f;
		}
	}
	const float Given = FMath::Min3(FuelBuffer, Rate * DeltaSeconds, Room);
	FuelBuffer -= Given;
	return Given;
}

UFGCharacterMovementComponent* AFPAPowerArmor::GetWearerMovement() const
{
	const AFGCharacterPlayer* Wearer = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	return Wearer ? Cast<UFGCharacterMovementComponent>(Wearer->GetCharacterMovement()) : nullptr;
}

TMap<const UFGCharacterMovementComponent*, AFPAPowerArmor::FSpeedAdd> AFPAPowerArmor::SpeedBonuses;

float AFPAPowerArmor::GetBladeRunnersFactor(const UFGCharacterMovementComponent* Movement)
{
	const AFGCharacterPlayer* Wearer = Movement ? Cast<AFGCharacterPlayer>(Movement->GetCharacterOwner()) : nullptr;
	const AFGJumpingStilts* Stilts = Wearer ? Cast<AFGJumpingStilts>(Wearer->GetEquipmentInSlot(EEquipmentSlot::ES_LEGS)) : nullptr;
	if (!Stilts)
	{
		return 1.f;
	}
	// mSprintSpeedFactor is protected; read it by reflection (Mk+ Blade Runners and similar mods set their own value).
	static const FFloatProperty* FactorProp = CastField<FFloatProperty>(AFGJumpingStilts::StaticClass()->FindPropertyByName(TEXT("mSprintSpeedFactor")));
	return FactorProp ? FMath::Max(FactorProp->GetPropertyValue_InContainer(Stilts), 1.f) : 1.f;
}

float AFPAPowerArmor::GetMaxSpeedBonus(const UFGCharacterMovementComponent* Movement, float GameSpeed)
{
	const FSpeedAdd* Add = SpeedBonuses.Find(Movement);
	if (Add && Movement->MovementMode == MOVE_Flying && Add->FlySpeed > 0.f)
	{
		// Hover Thrusters set the flying speed outright (a share of it unless sprinting).
		return (Movement->GetIsSprinting() ? Add->FlySpeed : Add->FlySpeed * FFPAContent::FlightCruiseShare) - GameSpeed;
	}
	if (Add && Movement->MovementMode == MOVE_Falling)
	{
		// Jetpack Thrusters: sideways top speed while thrusting grows with the thrust.
		return GameSpeed * (GetJetpackAirFactor(Movement) - 1.f);
	}
	if (!Add || Movement->MovementMode != MOVE_Walking || Movement->IsCrouching())
	{
		return 0.f;
	}
	// Blade Runners multiply the whole speed, suit bonus included (the user's choice). The game already applies their
	// factor to the base sprint; walking it doesn't, so with Sprint Servos the base walk gets it here too.
	const float Factor = GetBladeRunnersFactor(Movement);
	if (Movement->GetIsSprinting())
	{
		return Add->Sprint * Factor;
	}
	return Add->Walk > 0.f ? Add->Walk * Factor + GameSpeed * (Factor - 1.f) : Add->Walk;
}

void AFPAPowerArmor::ApplyMovementBonuses(bool bActive, const FFPASuitStats& Stats)
{
	UFGCharacterMovementComponent* Movement = bActive ? GetWearerMovement() : BonusTarget.Get();
	if (Movement && BonusTarget.IsValid() && Movement != BonusTarget.Get())
	{
		// Wearer changed (shouldn't happen, but never leave bonuses behind on someone).
		ApplyMovementBonuses(false, Stats);
	}
	if (!Movement)
	{
		SpeedBonuses.Remove(BonusTarget.Get());
		BonusTarget = nullptr;
		AppliedJumpDelta = 0.f;
		return;
	}

	// Bonuses are a share of the component's designed defaults, so they don't compound with each other or other mods.
	const UFGCharacterMovementComponent* Defaults = Movement->GetClass()->GetDefaultObject<UFGCharacterMovementComponent>();

	// Walk and sprint speed are never written: other mods (and the game) set those fields themselves, and adding to
	// them drifted. Instead a hook on GetMaxSpeed adds this on top of whatever the game works out (see FPAHooks).
	FSpeedAdd Speed;
	if (bActive)
	{
		Speed.Sprint = Stats.SprintSpeedAdd;
		Speed.Walk = Stats.WalkSpeedAdd;
		Speed.JetpackFactor = 1.f + FMath::Max(Stats.JetpackThrustBonus, 0.f);
		// The game's own Flying Mode keeps its own speed.
		const AFGCharacterPlayer* Wearer = Cast<AFGCharacterPlayer>(Movement->GetCharacterOwner());
		Speed.FlySpeed = (bFlightPowered || bOnGridPower) && !HasGameFlightMode(Wearer) ? Stats.FlightSpeed : 0.f;
	}
	const FSpeedAdd* Old = SpeedBonuses.Find(Movement);
	const FSpeedAdd Before = Old ? *Old : FSpeedAdd();
	if (!FMath::IsNearlyEqual(Before.Sprint, Speed.Sprint) || !FMath::IsNearlyEqual(Before.Walk, Speed.Walk))
	{
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("%s speed bonus: sprint %+.0f (game base %.0f), walk %+.0f (game base %.0f)"),
			HasAuthority() ? TEXT("Server") : TEXT("Client"), Speed.Sprint, Movement->mMaxSprintSpeed, Speed.Walk, Movement->MaxWalkSpeed);
	}
	if (bActive)
	{
		SpeedBonuses.Add(Movement, Speed);
	}
	else
	{
		SpeedBonuses.Remove(Movement);
	}

	// Jump height grows with the square of launch speed: (1 + extra height) times as high needs sqrt of that times the speed.
	const float WantJump = bActive ? Defaults->JumpZVelocity * (FMath::Sqrt(1.f + FMath::Max(Stats.JumpHeightBonus, 0.f)) - 1.f) : 0.f;

	// If the game put a value back to its default behind our back, our delta is gone: add it again from scratch.
	if (Movement == BonusTarget.Get())
	{
		auto Reset = [](float Value, float Default, float& Applied, const TCHAR* What)
		{
			if (Applied != 0.f && FMath::IsNearlyEqual(Value, Default))
			{
				UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("%s was reset by the game; applying the bonus again"), What);
				Applied = 0.f;
			}
		};
		Reset(Movement->JumpZVelocity, Defaults->JumpZVelocity, AppliedJumpDelta, TEXT("Jump velocity"));
	}
	if (!FMath::IsNearlyEqual(WantJump, AppliedJumpDelta))
	{
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("%s jump bonus %+.0f (velocity now %.0f)"),
			HasAuthority() ? TEXT("Server") : TEXT("Client"), WantJump, Movement->JumpZVelocity + WantJump - AppliedJumpDelta);
	}

	Movement->JumpZVelocity += WantJump - AppliedJumpDelta;

	AppliedJumpDelta = WantJump;
	BonusTarget = bActive ? Movement : nullptr;
}

float AFPAPowerArmor::AdjustDamage_Implementation(const float DamageAmount, const UDamageType* DamageType,
	AController* InstigatedBy, AActor* DamageCauser)
{
	float Damage = Super::AdjustDamage_Implementation(DamageAmount, DamageType, InstigatedBy, DamageCauser);

	// One line per kind of damage (type and what caused it) the suit sees, to tell which hazards reach it at all.
	if (DamageType && HasAuthority())
	{
		static TSet<FString> SeenDamage;
		const FString Key = DamageType->GetClass()->GetName() + TEXT(" from ") + (DamageCauser ? DamageCauser->GetClass()->GetName() : FString(TEXT("nothing")));
		if (!SeenDamage.Contains(Key))
		{
			SeenDamage.Add(Key);
			UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit saw damage: %s (%.1f)"), *Key, DamageAmount);
		}
	}

	if (Damage <= 0.f || !DamageType || !HasAuthority())
	{
		return Damage;
	}

	// Some damage (like falling out of the world) is meant to always get through.
	if (const UFGDamageType* FGDamageType = Cast<UFGDamageType>(DamageType); FGDamageType && FGDamageType->mPlayerIsAlwaysVulnerable)
	{
		return Damage;
	}

	const FFPASuitStats Stats = GetStats();
	const AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	const bool bPowered = bModulesOnline;
	float Absorbed = 0.f;

	if (Wearer && Wearer->GetFallDamageDamageType() && DamageType->IsA(Wearer->GetFallDamageDamageType()))
	{
		// Paid per meter fallen (the game caps fall damage near 100, so damage can't tell a 20 m drop from a 60 m one).
		// If the suit can't pay for the whole fall, the unpaid share of the damage gets through.
		if (Stats.bPreventsFallDamage && bPowered)
		{
			const float Meters = FMath::Max((FallApexZ - Wearer->GetActorLocation().Z) / 100.f, 1.f);
			const float Cost = Meters * Stats.EnergyPerFallMeter;
			const float Paid = FMath::Min(Energy, Cost);
			const float Blocked = Cost > 0.f ? Damage * Paid / Cost : Damage;
			Energy -= Paid;
			Damage -= Blocked;
			UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Fall Dampeners: %.0f m fall, blocked %.0f damage for %.1f MJ (%.0f got through)"),
				Meters, Blocked, Paid, Damage);
			return Damage;
		}
	}
	else if (FFPAContent::GetGasDamageTypes().ContainsByPredicate([DamageType](const TSubclassOf<UDamageType>& Gas) { return DamageType->IsA(Gas); }))
	{
		if (Stats.bBlocksGas && bPowered)
		{
			// Paid per second while in gas (see TickEnergy), not per point: block it all and note the exposure.
			ReportGas += Damage;
			GasExposure += Damage;
			LastGasTime = GetWorld()->GetTimeSeconds();
			Damage = 0.f;
		}
	}
	else if (FFPAContent::GetRadiationDamageType() && DamageType->IsA(FFPAContent::GetRadiationDamageType()))
	{
		if (Stats.bBlocksRadiation && bPowered)
		{
			// Paid per second while exposed (see TickEnergy), not per point: block it all and note the exposure.
			ReportRadiation += Damage;
			RadiationExposure += Damage;
			LastRadiationTime = GetWorld()->GetTimeSeconds();
			Damage = 0.f;
		}
	}
	else
	{
		// Attacks and other hits: plating first (free), then the shield pays for the rest with energy.
		const float Reduced = Damage * Stats.DamageReduction;
		Damage -= Reduced;
		ReportArmor += Reduced;
		if (Stats.ShieldEnergyPerDamage > 0.f && bPowered)
		{
			Damage = AbsorbWithEnergy(Damage, Stats.ShieldEnergyPerDamage, Absorbed);
			ReportShield += Absorbed;
		}
	}

	if (Damage > 0.f && GetWorld())
	{
		LastDamageTime = GetWorld()->GetTimeSeconds();
		PendingRepair = 0.f;
	}
	return Damage;
}

float AFPAPowerArmor::AbsorbWithEnergy(float Damage, float CostPerPoint, float& OutAbsorbed)
{
	OutAbsorbed = CostPerPoint > 0.f ? FMath::Min(Damage, Energy / CostPerPoint) : Damage;
	OutAbsorbed = FMath::Max(OutAbsorbed, 0.f);
	Energy = FMath::Max(Energy - OutAbsorbed * CostPerPoint, 0.f);
	return Damage - OutAbsorbed;
}

void AFPAPowerArmor::TickRepair(float DeltaSeconds, const FFPASuitStats& Stats)
{
	const AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGHealthComponent* Health = Wearer ? Wearer->GetHealthComponent() : nullptr;
	const UWorld* World = GetWorld();
	if (Stats.RepairRate <= 0.f || !bModulesOnline || !Health || !World || Health->IsDead()
		|| World->GetTimeSeconds() - LastDamageTime < FFPAContent::RepairDelay)
	{
		PendingRepair = 0.f;
		return;
	}
	const float Missing = Health->GetMaxHealth() - Health->GetCurrentHealth();
	if (Missing <= 0.01f)
	{
		PendingRepair = 0.f;
		return;
	}
	PendingRepair += Stats.RepairRate * DeltaSeconds;
	if (PendingRepair < 1.f && PendingRepair < Missing)
	{
		return;
	}
	float Amount = FMath::Min(PendingRepair, Missing);
	if (Stats.EnergyPerHealthRepaired > 0.f)
	{
		Amount = FMath::Min(Amount, FMath::Max(Energy - Stats.MaxEnergy * FFPAContent::RepairReserve, 0.f) / Stats.EnergyPerHealthRepaired);
	}
	PendingRepair = 0.f;
	if (Amount <= 0.f)
	{
		return;
	}
	Energy = FMath::Max(Energy - Amount * Stats.EnergyPerHealthRepaired, 0.f);
	Health->Heal(Amount);
	ReportRepair += Amount;
}

// ---------------------------------------------------------------------------------------------------------------------
// Local UI: HUD bar and module screen, only for whoever wears the suit on this machine

APlayerController* AFPAPowerArmor::GetLocalWearerController() const
{
	if (!IsEquipped() || !IsLocalInstigator())
	{
		return nullptr;
	}
	const APawn* PawnInstigator = GetInstigator();
	return PawnInstigator ? Cast<APlayerController>(PawnInstigator->GetController()) : nullptr;
}

void AFPAPowerArmor::UpdateLocalUi()
{
	APlayerController* PC = GetLocalWearerController();
	if (!PC)
	{
		HideAllUi();
		return;
	}

	if (!HudWidget)
	{
		HudWidget = CreateWidget<UFPAHudWidget>(PC, UFPAHudWidget::StaticClass());
		if (HudWidget)
		{
			HudWidget->AddToViewport(10);
		}
	}
	if (HudWidget)
	{
		// Hidden while a game menu is open (inventory, pause, customizer...: they all show the mouse cursor), like the
		// game's own HUD. Our own module screen shows the cursor too, but the bar stays there.
		const bool bGameMenuOpen = PC->bShowMouseCursor && !ModuleScreen;
		const ESlateVisibility Wanted = bGameMenuOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
		if (HudWidget->GetVisibility() != Wanted)
		{
			HudWidget->SetVisibility(Wanted);
		}
		HudWidget->SetEnergy(Energy, GetStats().MaxEnergy);
		HudWidget->SetGridPower(bOnGridPower);
		HudWidget->SetScreenPosition(FFPASettings::Get().HudPosition);
		if (const UFGCharacterMovementComponent* Movement = GetWearerMovement())
		{
			HudWidget->SetSpeed(Movement->Velocity.Size2D(), Movement->GetMaxSpeed());
		}
	}

	// Edge-detect the key ourselves. While the module screen is open it has keyboard focus and handles the key itself;
	// while any other menu shows the mouse cursor, the key is ignored so it doesn't fire under the game's own UI.
	RefreshBoundKeys(PC);
	const bool bKeyDown = PC->IsInputKeyDown(BoundModuleKey);
	if (bKeyDown && !bModuleKeyWasDown && !ModuleScreen && !PC->bShowMouseCursor)
	{
		ToggleModuleScreen();
	}
	bModuleKeyWasDown = bKeyDown;

	// Third person view (same rule: not while a game menu has the mouse cursor).
	const bool bViewKeyDown = PC->IsInputKeyDown(BoundViewKey);
	if (bViewKeyDown && !bViewKeyWasDown && !ModuleScreen && !PC->bShowMouseCursor)
	{
		ToggleThirdPerson();
	}
	bViewKeyWasDown = bViewKeyDown;

	// Boost Jets.
	const bool bBoostKeyDown = PC->IsInputKeyDown(BoundBoostKey);
	if (bBoostKeyDown && !bBoostKeyWasDown && !ModuleScreen && !PC->bShowMouseCursor)
	{
		TryBoost();
	}
	bBoostKeyWasDown = bBoostKeyDown;
}

void AFPAPowerArmor::ToggleModuleScreen()
{
	if (ModuleScreen)
	{
		ModuleScreen->Close();
		ModuleScreen = nullptr;
		// If it was closed with the module key, that key is still held: wait for its release before reopening.
		bModuleKeyWasDown = true;
		return;
	}
	APlayerController* PC = GetLocalWearerController();
	if (!PC)
	{
		return;
	}
	ModuleScreen = CreateWidget<UFPAModuleScreen>(PC, UFPAModuleScreen::StaticClass());
	if (ModuleScreen)
	{
		ModuleScreen->Open(this, BoundModuleKey.IsValid() ? BoundModuleKey : ModuleScreenKey);
	}
}

void AFPAPowerArmor::HideAllUi()
{
	if (ModuleScreen)
	{
		ModuleScreen->Close();
		ModuleScreen = nullptr;
	}
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
		HudWidget = nullptr;
	}
	bModuleKeyWasDown = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Modules

void AFPAPowerArmor::RequestInstallModule(TSubclassOf<UFPAModuleDescriptor> Module)
{
	Server_InstallModule(Module);
}

void AFPAPowerArmor::RequestRemoveModule(int32 SlotIndex)
{
	Server_RemoveModule(SlotIndex);
}

void AFPAPowerArmor::Server_InstallModule_Implementation(TSubclassOf<UFPAModuleDescriptor> Module)
{
	AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGInventoryComponent* Inventory = Wearer ? Wearer->GetInventory() : nullptr;
	if (!Module || !Inventory || !Inventory->HasItems(Module, 1))
	{
		return;
	}
	NormalizeSlots();
	const int32 FreeSlot = FindFreeSlot();
	if (FreeSlot == INDEX_NONE)
	{
		return;
	}
	Inventory->Remove(Module, 1);
	Modules[FreeSlot] = Module;
	FlushItemState();
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Installed %s in slot %d"), *Module->GetName(), FreeSlot);
}

int32 AFPAPowerArmor::InstallFromInventoryStack(UFGInventoryComponent* Source, int32 SourceIndex)
{
	FInventoryStack Stack;
	if (!HasAuthority() || !Source || !Source->GetStackFromIndex(SourceIndex, Stack) || !Stack.HasItems())
	{
		return 0;
	}
	const TSubclassOf<UFGItemDescriptor> ItemClass = Stack.Item.GetItemClass();
	if (!ItemClass || !ItemClass->IsChildOf(UFPAModuleDescriptor::StaticClass()))
	{
		return 0;
	}
	NormalizeSlots();
	int32 Installed = 0;
	for (int32 Slot = 0; Slot < FMath::Min(Modules.Num(), GetNumSlots()) && Installed < Stack.NumItems; ++Slot)
	{
		if (!Modules[Slot])
		{
			Modules[Slot] = TSubclassOf<UFPAModuleDescriptor>(*ItemClass);
			++Installed;
		}
	}
	if (Installed > 0)
	{
		Source->RemoveFromIndex(SourceIndex, Installed);
		FlushItemState();
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Installed %d x %s by drag and drop"), Installed, *ItemClass->GetName());
	}
	return Installed;
}

void AFPAPowerArmor::Server_RemoveModule_Implementation(int32 SlotIndex)
{
	AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGInventoryComponent* Inventory = Wearer ? Wearer->GetInventory() : nullptr;
	if (!Inventory || !Modules.IsValidIndex(SlotIndex) || !Modules[SlotIndex])
	{
		return;
	}
	const FInventoryStack Stack(1, Modules[SlotIndex]);
	if (!Inventory->HasEnoughSpaceForStack(Stack))
	{
		return;
	}
	Inventory->AddStack(Stack);
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Removed %s from slot %d"), *Modules[SlotIndex]->GetName(), SlotIndex);
	Modules[SlotIndex] = nullptr;
	Energy = FMath::Min(Energy, GetStats().MaxEnergy);
	FlushItemState();
}

bool AFPAPowerArmor::IsFuelEnabled(TSubclassOf<UFGItemDescriptor> Fuel) const
{
	return bFuelChoiceMade ? EnabledFuels.Contains(Fuel) : FFPAContent::GetDefaultGeneratorFuels().Contains(Fuel);
}

void AFPAPowerArmor::RequestSetFuelEnabled(TSubclassOf<UFGItemDescriptor> Fuel, bool bEnabled)
{
	Server_SetFuelEnabled(Fuel, bEnabled);
}

void AFPAPowerArmor::Server_SetFuelEnabled_Implementation(TSubclassOf<UFGItemDescriptor> Fuel, bool bEnabled)
{
	if (!Fuel || !FFPAContent::GetGeneratorFuels().Contains(Fuel))
	{
		return;
	}
	// The first pick starts from the defaults, so turning one fuel on doesn't turn the others off.
	if (!bFuelChoiceMade)
	{
		EnabledFuels = FFPAContent::GetDefaultGeneratorFuels();
		bFuelChoiceMade = true;
	}
	if (bEnabled)
	{
		EnabledFuels.AddUnique(Fuel);
	}
	else
	{
		EnabledFuels.Remove(Fuel);
	}
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Fuel Generator: %s %s (%d fuels on)"), *Fuel->GetName(),
		bEnabled ? TEXT("on") : TEXT("off"), EnabledFuels.Num());
	FlushItemState();
}

// ---------------------------------------------------------------------------------------------------------------------
// Equip and item state

void AFPAPowerArmor::Equip(AFGCharacterPlayer* Character)
{
	Super::Equip(Character);
	// Server RPCs need the suit to be owned by the wearer's connection.
	if (HasAuthority() && Character && GetOwner() != Character)
	{
		SetOwner(Character);
	}
	// Only the server sizes the slots. A joined player's machine may not know the milestones yet, and would cut them.
	if (HasAuthority())
	{
		NormalizeSlots();
	}
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Exosuit equipped (energy %.1f / %.1f MJ)"), Energy, GetStats().MaxEnergy);
}

void AFPAPowerArmor::UnEquip()
{
	if (HasAuthority())
	{
		FlushItemState();
	}
	UpdateWearerMoveTrust(true);
	LeaveThirdPerson();
	UpdateSuitTint(false);
	ReleaseFlight();
	// Take movement bonuses off while we still know the wearer.
	ApplyMovementBonuses(false, GetStats());
	HideAllUi();
	Super::UnEquip();
}

void AFPAPowerArmor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UpdateWearerMoveTrust(true);
	LeaveThirdPerson();
	UpdateSuitTint(false);
	ReleaseFlight();
	ApplyMovementBonuses(false, GetStats());
	HideAllUi();
	Super::EndPlay(EndPlayReason);
}

void AFPAPowerArmor::LoadFromItemState_Implementation(const FFGDynamicStruct& ItemState)
{
	Super::LoadFromItemState_Implementation(ItemState);

	// The server owns the suit's state, and players who joined get it by replication. Loading it here too would put an
	// older copy over what the server sent, and the server wouldn't send it again: slots it added for milestones went missing.
	if (!HasAuthority())
	{
		return;
	}

	const FFPAPowerArmorItemState* State = ItemState.GetValuePtr<FFPAPowerArmorItemState>();
	Modules = State ? State->Modules : TArray<TSubclassOf<UFPAModuleDescriptor>>();
	NormalizeSlots();

	// A brand-new suit (Energy < 0) starts empty and charges up.
	const float Stored = State ? State->Energy : -1.f;
	Energy = Stored >= 0.f ? FMath::Min(Stored, GetStats().MaxEnergy) : 0.f;
	FuelBuffer = State ? FMath::Max(State->FuelBuffer, 0.f) : 0.f;
	bFuelChoiceMade = State && State->bFuelChoiceMade;
	EnabledFuels = bFuelChoiceMade ? State->EnabledFuels : TArray<TSubclassOf<UFGItemDescriptor>>();

	int32 Installed = 0;
	for (const TSubclassOf<UFPAModuleDescriptor>& Module : Modules)
	{
		Installed += Module ? 1 : 0;
	}
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Suit state loaded: %s, %d modules, %.1f MJ stored"),
		State ? TEXT("saved state found") : TEXT("no saved state (new suit)"), Installed, Stored);
}

FFGDynamicStruct AFPAPowerArmor::SaveToItemState_Implementation() const
{
	FFPAPowerArmorItemState State;
	State.Energy = Energy;
	State.Modules = Modules;
	State.FuelBuffer = FuelBuffer;
	State.bFuelChoiceMade = bFuelChoiceMade;
	State.EnabledFuels = EnabledFuels;
	return FFGDynamicStruct(State);
}

// ---------------------------------------------------------------------------------------------------------------------
// Suit tint

namespace
{
	/** True while the suit itself applies customization, so the hook doesn't mistake that for the game resetting it. */
	bool bApplyingSuitTint = false;

	// Primary (main suit) and secondary colors, in linear space. Mk.1 red; Mk.2 purple; Mk.3 gold.
	const FLinearColor SuitTintPrimary[] = { FLinearColor(0.55f, 0.02f, 0.015f), FLinearColor(0.28f, 0.03f, 0.55f), FLinearColor(0.62f, 0.36f, 0.03f) };
	const FLinearColor SuitTintSecondary[] = { FLinearColor(0.12f, 0.01f, 0.01f), FLinearColor(0.06f, 0.01f, 0.12f), FLinearColor(0.14f, 0.07f, 0.01f) };
}

void AFPAPowerArmor::UpdateSuitTint(bool bWorn)
{
	AFGCharacterPlayer* Character = bWorn ? GetInstigatorCharacter() : nullptr;
	const FFPAResearchEffect& Research = GetResearch();
	const uint8 Wanted = Character ? (Research.bSuitMk3 ? 3 : (Research.bSuitMk2 ? 2 : 1)) : 0;
	if (Wanted == AppliedTint && Character == TintedCharacter.Get())
	{
		return;
	}

	TGuardValue<bool> Guard(bApplyingSuitTint, true);
	if (Wanted == 0)
	{
		// Back to the wearer's own colors.
		AFGCharacterPlayer* Previous = TintedCharacter.Get();
		if (Previous && AppliedTint != 0)
		{
			Previous->ApplyPlayerCustomizationData(Previous->GetCachedPlayerCustomizationData());
			UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit tint removed"));
		}
		AppliedTint = 0;
		TintedCharacter = nullptr;
		return;
	}

	FPlayerCustomizationData Data = Character->GetCachedPlayerCustomizationData();
	Data.PrimaryColor = SuitTintPrimary[Wanted - 1];
	Data.SecondaryColor = SuitTintSecondary[Wanted - 1];
	Character->ApplyPlayerCustomizationData(Data);
	AppliedTint = Wanted;
	TintedCharacter = Character;
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit tint applied: %s"), Wanted == 3 ? TEXT("gold (Mk.3)") : (Wanted == 2 ? TEXT("purple (Mk.2)") : TEXT("red")));
}

void AFPAPowerArmor::InstallTintHook()
{
	// The game applies the wearer's own colors again on load, respawn, or after a change in the customizer; the next
	// suit Tick puts the tint back.
	SUBSCRIBE_METHOD_AFTER(AFGCharacterPlayer::ApplyPlayerCustomizationData,
		[](AFGCharacterPlayer* Character, const FPlayerCustomizationData&)
		{
			if (bApplyingSuitTint || !Character)
			{
				return;
			}
			if (AFPAPowerArmor* Suit = Cast<AFPAPowerArmor>(Character->GetEquipmentInSlot(EEquipmentSlot::ES_BODY)))
			{
				Suit->AppliedTint = 0;
			}
		});
}

// ---------------------------------------------------------------------------------------------------------------------
// Third person view

void AFPAPowerArmor::ToggleThirdPerson()
{
	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	if (!Character)
	{
		return;
	}
	const bool bToThird = Character->GetCameraMode() != ECameraMode::ECM_ThirdPerson;
	Character->SetCameraMode(bToThird ? ECameraMode::ECM_ThirdPerson : ECameraMode::ECM_FirstPerson);
	bThirdPersonBySuit = bToThird;
	UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit view: %s person"), bToThird ? TEXT("third") : TEXT("first"));
}

void AFPAPowerArmor::LeaveThirdPerson()
{
	AFGCharacterPlayer* Character = bThirdPersonBySuit && IsLocalInstigator() ? GetInstigatorCharacter() : nullptr;
	if (Character && Character->GetCameraMode() == ECameraMode::ECM_ThirdPerson)
	{
		Character->SetCameraMode(ECameraMode::ECM_FirstPerson);
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit view: back to first person (suit taken off)"));
	}
	bThirdPersonBySuit = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Rebindable keys

namespace
{
	/**
	 * The key bound to one of our input actions (Content/Input, made by Tools/make_input_assets.py). Returns Fallback if
	 * the game doesn't know the action (so the suit still works), or an invalid key if the player cleared the binding.
	 */
	FKey FindBoundSuitKey(APlayerController* PC, const TCHAR* ActionPath, const TCHAR* MappingName, const FKey& Fallback)
	{
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, ActionPath);
		FKey Key;
		if (!Action || !UFGInputLibrary::GetCurrentMappingForInputAction(PC, Action, Key, TArray<FKey>(), FName(MappingName), nullptr))
		{
			return Fallback;
		}
		return Key;
	}
}

void AFPAPowerArmor::FindBoundKeys(APlayerController* PC, FKey& OutModule, FKey& OutView, FKey& OutBoost)
{
	const AFPAPowerArmor* Defaults = GetDefault<AFPAPowerArmor>();
	OutModule = FindBoundSuitKey(PC, TEXT("/FicsitPowerArmor/Input/IA_FPA_ModuleScreen.IA_FPA_ModuleScreen"), TEXT("FPA_ModuleScreen"), Defaults->ModuleScreenKey);
	OutView = FindBoundSuitKey(PC, TEXT("/FicsitPowerArmor/Input/IA_FPA_ThirdPerson.IA_FPA_ThirdPerson"), TEXT("FPA_ThirdPerson"), Defaults->ThirdPersonKey);
	OutBoost = FindBoundSuitKey(PC, TEXT("/FicsitPowerArmor/Input/IA_FPA_Boost.IA_FPA_Boost"), TEXT("FPA_Boost"), Defaults->BoostKey);
}

void AFPAPowerArmor::RefreshBoundKeys(APlayerController* PC)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	if (KeysCheckedTime >= 0.0 && Now - KeysCheckedTime < 1.0 && Now >= KeysCheckedTime)
	{
		return;
	}
	KeysCheckedTime = Now;

	FKey Module, View, Boost;
	FindBoundKeys(PC, Module, View, Boost);
	if (Module != BoundModuleKey || View != BoundViewKey || Boost != BoundBoostKey)
	{
		BoundModuleKey = Module;
		BoundViewKey = View;
		BoundBoostKey = Boost;
		UE_LOG(LogFicsitPowerArmor, Verbose, TEXT("Suit keys: module screen %s, third person %s, boost %s"),
			*BoundModuleKey.GetDisplayName().ToString(), *BoundViewKey.GetDisplayName().ToString(), *BoundBoostKey.GetDisplayName().ToString());
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Jetpack Thrusters

bool AFPAPowerArmor::GetJetpackBoost(const AFGJetPack* Jetpack, FFPASuitStats& OutStats)
{
	const AFGCharacterPlayer* Wearer = Jetpack ? Jetpack->GetInstigatorCharacter() : nullptr;
	const AFPAPowerArmor* Suit = Wearer ? Cast<AFPAPowerArmor>(Wearer->GetEquipmentInSlot(EEquipmentSlot::ES_BODY)) : nullptr;
	if (!Suit || !Suit->IsEquipped() || !Suit->bModulesOnline)
	{
		return false;
	}
	OutStats = Suit->GetStats();
	return OutStats.JetpackThrustBonus > 0.f;
}

float AFPAPowerArmor::GetJetpackAirFactor(const UFGCharacterMovementComponent* Movement)
{
	const FSpeedAdd* Add = SpeedBonuses.Find(Movement);
	if (!Add || Add->JetpackFactor <= 1.f)
	{
		return 1.f;
	}
	const AFGCharacterPlayer* Wearer = Cast<AFGCharacterPlayer>(Movement->GetCharacterOwner());
	const AFGJetPack* Jetpack = Wearer ? Cast<AFGJetPack>(Wearer->GetEquipmentInSlot(EEquipmentSlot::ES_BACK)) : nullptr;
	return Jetpack && Jetpack->IsThrusting() ? Add->JetpackFactor : 1.f;
}

void AFPAPowerArmor::InstallJetpackHooks()
{
	// Sideways steering: the jetpack boosts air control while it thrusts; the Thrusters multiply that boost. (Sideways
	// top speed is raised in GetMaxSpeedBonus.)
	SUBSCRIBE_METHOD(AFGJetPack::BoostAirControl,
		[](auto& Scope, const AFGJetPack* Jetpack, float DeltaTime, float TickAirControl, const FVector& FallAcceleration)
		{
			FFPASuitStats Stats;
			if (!Jetpack->IsThrusting() || !GetJetpackBoost(Jetpack, Stats))
			{
				return;
			}
			const float AirControl = Scope(Jetpack, DeltaTime, TickAirControl, FallAcceleration);
			Scope.Override(AirControl * (1.f + Stats.JetpackThrustBonus));
		});

	// Thrust: the jetpack's fuel parameters are shared by every jetpack burning that fuel, so they are only raised for
	// the length of this one call (game thread), then put back. The climb-speed cap goes up with the thrust, or more
	// thrust would only reach the same top speed sooner.
	SUBSCRIBE_METHOD(AFGJetPack::CalculateVelocityWhenThrusting,
		[](auto& Scope, const AFGJetPack* Jetpack, FVector& Velocity, float DeltaTime)
		{
			FFPASuitStats Stats;
			if (!GetJetpackBoost(Jetpack, Stats) || !Jetpack->mAllowedFuelTypes.IsValidIndex(Jetpack->mCurrentFuelType))
			{
				return;
			}
			UFGJetPackFuelParameters* Params = Jetpack->mAllowedFuelTypes[Jetpack->mCurrentFuelType];
			if (!Params)
			{
				return;
			}
			const float Factor = 1.f + Stats.JetpackThrustBonus;
			const float Power = Params->mThrustPower;
			const float ClimbCap = Params->mVelocityZExtreme;
			Params->mThrustPower = Power * Factor;
			Params->mVelocityZExtreme = ClimbCap * Factor;
			Scope(Jetpack, Velocity, DeltaTime);
			Params->mThrustPower = Power;
			Params->mVelocityZExtreme = ClimbCap;
		});

	// Fuel use and refill: scale the time step the jetpack burns or refills its tank over.
	SUBSCRIBE_METHOD(AFGJetPack::ConsumeFuel,
		[](auto& Scope, AFGJetPack* Jetpack, float Delta)
		{
			FFPASuitStats Stats;
			if (GetJetpackBoost(Jetpack, Stats) && Stats.JetpackFuelFactor != 1.f)
			{
				Scope(Jetpack, Delta * Stats.JetpackFuelFactor);
			}
		});
	SUBSCRIBE_METHOD(AFGJetPack::RegenerateFuel,
		[](auto& Scope, AFGJetPack* Jetpack, const float Delta)
		{
			FFPASuitStats Stats;
			if (GetJetpackBoost(Jetpack, Stats) && Stats.JetpackRefillFactor != 1.f)
			{
				Scope(Jetpack, Delta * Stats.JetpackRefillFactor);
			}
		});

	// Refill in mid-air: the game's tick (on the server) only refills the tank while the wearer is neither falling nor
	// flying. The refill itself has no such check, so run it in exactly those cases. It still takes fuel from the
	// inventory, and goes through the hook above for the refill speed.
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGJetPack::Tick, GetMutableDefault<AFGJetPack>(),
		[](AFGJetPack* Jetpack, const float DeltaTime)
		{
			FFPASuitStats Stats;
			if (!Jetpack->HasAuthority() || !GetJetpackBoost(Jetpack, Stats))
			{
				return;
			}
			const AFGCharacterPlayer* Wearer = Jetpack->GetInstigatorCharacter();
			AFPAPowerArmor* Suit = Cast<AFPAPowerArmor>(Wearer->GetEquipmentInSlot(EEquipmentSlot::ES_BODY));
			const UCharacterMovementComponent* Movement = Wearer->GetCharacterMovement();
			// Holding the key on an empty tank counts as using it, or every drop refilled would burn right away.
			if (!Suit || !Movement || Jetpack->mIsThrusting || Jetpack->mWantsToThrust)
			{
				if (Suit)
				{
					Suit->JetpackIdleSeconds = 0.f;
				}
				return;
			}
			Suit->JetpackIdleSeconds += DeltaTime;
			if (Suit->JetpackIdleSeconds >= JetpackAirRefillDelay && (Movement->IsFalling() || Movement->IsFlying()))
			{
				Jetpack->RegenerateFuel(DeltaTime);
			}
		});
}

// ---------------------------------------------------------------------------------------------------------------------
// Hover Thrusters and Boost Jets

bool AFPAPowerArmor::HasGameFlightMode(const AFGCharacterPlayer* Wearer)
{
	const AFGPlayerState* State = Wearer ? Wearer->GetPlayerState<AFGPlayerState>() : nullptr;
	return State && State->GetPlayerRules().FlightMode;
}

void AFPAPowerArmor::StopFlight(AFGCharacterPlayer* Wearer)
{
	UCharacterMovementComponent* Movement = Wearer ? Wearer->GetCharacterMovement() : nullptr;
	if (!Movement || Movement->MovementMode != MOVE_Flying)
	{
		return;
	}
	// What the game does when flight is switched off: no more cheat flying, and fall from here.
	Movement->bCheatFlying = false;
	Movement->SetMovementMode(MOVE_Falling);
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("%s: flight ended"), Wearer->HasAuthority() ? TEXT("Server") : TEXT("Client"));
}

void AFPAPowerArmor::UpdateGridPower(const FFPASuitStats& Stats)
{
	const AFGCharacterPlayer* Wearer = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	const UWorld* World = GetWorld();
	const bool bWasOnGrid = bOnGridPower;
	if (!Wearer || !World || Stats.FlightSpeed <= 0.f)
	{
		GridWire = nullptr;
		GridSearchTime = -1000.f;
		bOnGridPower = false;
		return;
	}
	const FVector Here = Wearer->GetActorLocation();
	const float Now = World->GetTimeSeconds();

	// Stay on the same line while it lasts. That's one distance check, instead of a search through every line.
	if (const AFGBuildableWire* Current = GridWire.Get())
	{
		const float Distance = GetDistanceToWire(Current, Here);
		if (Distance >= 0.f && Distance <= FFPAContent::GridRangeHold && IsWirePowered(Current))
		{
			return;
		}
	}
	if (bOnGridPower)
	{
		GridSearchTime = -1000.f;  // lost our line: look for the next one right away
	}
	GridWire = nullptr;

	// Search again once the wearer has moved far enough to reach the nearest line, or every 2 s for changes to the grid.
	const float Since = Now - GridSearchTime;
	if (Since < 0.25f || (Since < 2.f && FVector::Dist(Here, GridSearchLocation) < GridSearchClearance))
	{
		return;
	}
	float Nearest = UE_BIG_NUMBER;
	for (TActorIterator<AFGBuildableWire> It(World); It; ++It)
	{
		const float Distance = GetDistanceToWire(*It, Here);
		if (Distance >= 0.f && Distance < Nearest && IsWirePowered(*It))
		{
			Nearest = Distance;
			GridWire = *It;
		}
	}
	GridSearchTime = Now;
	GridSearchLocation = Here;
	GridSearchClearance = FMath::Max(Nearest - FFPAContent::GridRange, 0.f);
	bOnGridPower = Nearest <= FFPAContent::GridRange;
	if (!bOnGridPower)
	{
		GridWire = nullptr;
	}
	if (bOnGridPower != bWasOnGrid)
	{
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Hover Thrusters on %s (nearest powered line %.0f m, energy %.1f MJ)"),
			bOnGridPower ? TEXT("grid power") : TEXT("suit energy"), FMath::Min(Nearest / 100.f, 99999.f), Energy);
	}
}

void AFPAPowerArmor::UpdateFlight(const FFPASuitStats& Stats)
{
	AFGCharacterPlayer* Wearer = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	if (FlightWearer.IsValid() && FlightWearer.Get() != Wearer)
	{
		ReleaseFlight();
	}
	UFGCharacterMovementComponent* Movement = GetWearerMovement();
	if (!Wearer || !Movement)
	{
		return;
	}

	// Flight cuts out at the reserve, so the Fall Dampeners can still pay for the landing, and comes back a little above it.
	const float Reserve = FMath::Max(Stats.MaxEnergy * FFPAContent::FlightReserve, FFPAContent::FlightReserveMin);
	if (Energy <= Reserve)
	{
		bFlightPowered = false;
	}
	else if (Energy >= FMath::Min(Reserve + FFPAContent::FlightRestart, Stats.MaxEnergy - 0.01f))
	{
		bFlightPowered = true;
	}

	// The game's own flight (double-tap Jump) is allowed while Hover Thrusters can keep it up. A player with the game's
	// Flying Mode on (Advanced Game Settings) keeps it either way, and flies for free.
	const bool bGameFlight = HasGameFlightMode(Wearer);
	const bool bCanFly = Stats.FlightSpeed > 0.f && (bOnGridPower || (bModulesOnline && bFlightPowered));
	const bool bToggleable = bCanFly || bGameFlight;
	if (Wearer->mFlyingIsToggleable != bToggleable)
	{
		Wearer->SetIsFlyingToggleable(bToggleable);
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("%s: flight %s (Hover Thrusters %s, energy %.1f MJ, reserve %.1f, grid power %s, game Flying Mode %s)"),
			HasAuthority() ? TEXT("Server") : TEXT("Client"), bToggleable ? TEXT("available") : TEXT("unavailable"),
			Stats.FlightSpeed > 0.f ? TEXT("installed") : TEXT("not installed"), Energy, Reserve, bOnGridPower ? TEXT("on") : TEXT("off"), bGameFlight ? TEXT("on") : TEXT("off"));
	}
	FlightWearer = Wearer;

	const bool bFlying = Movement->MovementMode == MOVE_Flying;
	if (bFlying && !bCanFly && !bGameFlight)
	{
		StopFlight(Wearer);
	}

	// Once per flight: the game's own flying numbers next to ours, to tune the module.
	static bool bWasFlying = false;
	if (bFlying && !bWasFlying)
	{
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Flying: top speed %.0f (game fly %.0f, fly sprint %.0f, ours %.0f), vertical %.0f / sprint %.0f, sprinting %d"),
			Movement->GetMaxSpeed(), Movement->MaxFlySpeed, Movement->mMaxFlySprintSpeed, Stats.FlightSpeed,
			Movement->mVerticalFlyingSpeed, Movement->mVerticalFlyingSprintSpeed, Movement->GetIsSprinting() ? 1 : 0);
	}
	bWasFlying = bFlying;
}

void AFPAPowerArmor::ReleaseFlight()
{
	AFGCharacterPlayer* Previous = FlightWearer.Get();
	FlightWearer = nullptr;
	if (!Previous || Previous->IsActorBeingDestroyed())
	{
		return;
	}
	const bool bGameFlight = HasGameFlightMode(Previous);
	if (!bGameFlight)
	{
		StopFlight(Previous);
	}
	if (Previous->mFlyingIsToggleable != bGameFlight)
	{
		Previous->SetIsFlyingToggleable(bGameFlight);
	}
}

TMap<const UFGCharacterMovementComponent*, AFPAPowerArmor::FFlightDash> AFPAPowerArmor::FlightDashes;

bool AFPAPowerArmor::IsInFlight(const UFGCharacterMovementComponent* Movement)
{
	return Movement && (Movement->MovementMode == MOVE_Flying || (Movement->MovementMode == MOVE_Custom
		&& (Movement->CustomMovementMode == ECustomMovementMode::CMM_Hover || Movement->CustomMovementMode == ECustomMovementMode::CMM_HoverSlowFall)));
}

bool AFPAPowerArmor::TickFlightDash(UFGCharacterMovementComponent* Movement, float DeltaSeconds)
{
	if (FlightDashes.IsEmpty())
	{
		return false;
	}
	const FFlightDash* Found = FlightDashes.Find(Movement);
	const UWorld* World = Found ? Movement->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	const FFlightDash Dash = *Found;
	const float Elapsed = World->GetTimeSeconds() - Dash.StartTime;
	if (Elapsed < 0.f || Elapsed >= FFPAContent::BoostHoldTime + FFPAContent::BoostEaseTime || !IsInFlight(Movement) || !Movement->UpdatedComponent)
	{
		FlightDashes.Remove(Movement);
		return false;
	}
	if (DeltaSeconds < UCharacterMovementComponent::MIN_TICK_TIME)
	{
		return false;
	}

	// Full speed for BoostHoldTime, then ease back to the speed from before the dash.
	const float Ease = FMath::Clamp((Elapsed - FFPAContent::BoostHoldTime) / FFPAContent::BoostEaseTime, 0.f, 1.f);
	Movement->Velocity = Dash.Direction * (Dash.CarrySpeed + Dash.AddedSpeed * (1.f - FMath::SmoothStep(0.f, 1.f, Ease)));

	// The same move the engine's flying does: sweep, then slide along whatever is in the way.
	const FVector Start = Movement->UpdatedComponent->GetComponentLocation();
	const FVector Delta = Movement->Velocity * DeltaSeconds;
	FHitResult Hit(1.f);
	Movement->SafeMoveUpdatedComponent(Delta, Movement->UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.Time < 1.f)
	{
		Movement->HandleImpact(Hit, DeltaSeconds, Delta);
		Movement->SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
		if (Movement->UpdatedComponent)
		{
			Movement->Velocity = (Movement->UpdatedComponent->GetComponentLocation() - Start) / DeltaSeconds;
		}
	}
	return true;
}

void AFPAPowerArmor::TryBoost()
{
	const FFPASuitStats Stats = GetStats();
	const AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	const UFGCharacterMovementComponent* Movement = GetWearerMovement();
	const UWorld* World = GetWorld();
	if (!Wearer || !Movement || !World || Stats.BoostSpeed <= 0.f || !bModulesOnline)
	{
		return;
	}
	// In the air only: falling (a jump, a Jetpack), flying or on the Hoverpack.
	if (!Movement->IsFalling() && !IsInFlight(Movement))
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	if (Now - LastBoostTime < FFPAContent::BoostCooldown || Energy < Stats.EnergyPerBoost)
	{
		return;
	}
	LastBoostTime = Now;
	const FVector Direction = Wearer->GetControlRotation().Vector();
	if (!HasAuthority())
	{
		ApplyBoost(Direction, Stats.BoostSpeed);  // straight away on this machine; the server does it for real
	}
	Server_Boost(Direction);
}

void AFPAPowerArmor::Server_Boost_Implementation(FVector_NetQuantizeNormal Direction)
{
	const FFPASuitStats Stats = GetStats();
	const UFGCharacterMovementComponent* Movement = GetWearerMovement();
	const UWorld* World = GetWorld();
	if (!Movement || !World || Stats.BoostSpeed <= 0.f || !bModulesOnline || Energy < Stats.EnergyPerBoost
		|| (!Movement->IsFalling() && !IsInFlight(Movement)))
	{
		return;
	}
	// A little slack on the cooldown: the wearer's machine timed it on its own clock.
	const float Now = World->GetTimeSeconds();
	if (Now - ServerLastBoostTime < FFPAContent::BoostCooldown - 0.25f)
	{
		return;
	}
	ServerLastBoostTime = Now;
	Energy = FMath::Max(Energy - Stats.EnergyPerBoost, 0.f);
	// The wearer's machine ran this dash already. Until it's over (and a little longer, for the request's trip here),
	// believe where it says they are. A dash in flight is over once it has slowed down; one in the air, near the cooldown.
	const float DashSeconds = IsInFlight(Movement) ? FFPAContent::BoostHoldTime + FFPAContent::BoostEaseTime : FFPAContent::BoostCooldown;
	TrustWearerMoves(DashSeconds + 0.5f);
	ApplyBoost(FVector(Direction).GetSafeNormal(), Stats.BoostSpeed);
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Boost Jets: dash %.0f m/s %s for %.1f MJ"), Stats.BoostSpeed / 100.f,
		Movement->MovementMode == MOVE_Flying ? TEXT("in flight") : IsInFlight(Movement) ? TEXT("on the Hoverpack") : TEXT("in the air"), Stats.EnergyPerBoost);
}

void AFPAPowerArmor::TrustWearerMoves(float Seconds)
{
	UFGCharacterMovementComponent* Movement = GetWearerMovement();
	const APawn* Wearer = GetInstigator();
	const UWorld* World = GetWorld();
	// The host's own character has no other machine to listen to.
	if (!HasAuthority() || !Movement || !Wearer || Wearer->IsLocallyControlled() || !World)
	{
		return;
	}
	if (TrustedMovement.Get() != Movement)
	{
		UpdateWearerMoveTrust(true);
		TrustedMovement = Movement;
		bTrustPrevIgnoreErrors = Movement->bIgnoreClientMovementErrorChecksAndCorrection;
		bTrustPrevAcceptPosition = Movement->bServerAcceptClientAuthoritativePosition;
		Movement->bIgnoreClientMovementErrorChecksAndCorrection = true;
		Movement->bServerAcceptClientAuthoritativePosition = true;
	}
	TrustMovesUntil = FMath::Max(TrustMovesUntil, World->GetTimeSeconds() + Seconds);
}

void AFPAPowerArmor::UpdateWearerMoveTrust(bool bNow)
{
	if (!TrustedMovement.IsValid())
	{
		TrustedMovement = nullptr;
		return;
	}
	const UWorld* World = GetWorld();
	if (!bNow && World && World->GetTimeSeconds() < TrustMovesUntil)
	{
		return;
	}
	UFGCharacterMovementComponent* Movement = TrustedMovement.Get();
	Movement->bIgnoreClientMovementErrorChecksAndCorrection = bTrustPrevIgnoreErrors;
	Movement->bServerAcceptClientAuthoritativePosition = bTrustPrevAcceptPosition;
	TrustedMovement = nullptr;
	TrustMovesUntil = -1.f;
}

void AFPAPowerArmor::ApplyBoost(const FVector& Direction, float Speed)
{
	AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGCharacterMovementComponent* Movement = GetWearerMovement();
	if (!Wearer || !Movement || Direction.IsNearlyZero() || !GetWorld())
	{
		return;
	}
	if (IsInFlight(Movement))
	{
		// Flying: launching would drop us into a fall, so TickFlightDash moves us for a moment, on top of the speed we had.
		FFlightDash Dash;
		Dash.Direction = Direction;
		Dash.CarrySpeed = FMath::Max(FVector::DotProduct(Movement->Velocity, Direction), 0.0);
		Dash.AddedSpeed = Speed;
		Dash.StartTime = GetWorld()->GetTimeSeconds();
		FlightDashes.Add(Movement, Dash);
	}
	else
	{
		// Falling: replace the current momentum with the dash (the fall carries it on).
		Wearer->LaunchCharacter(Direction * Speed, true, true);
	}
}
