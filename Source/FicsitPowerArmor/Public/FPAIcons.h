#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/**
 * The mod's icons: base-game icons recolored at startup (e.g. the Blade Runners with their blue turned red for Sprint
 * Servos). The game's own art is drawn into an offscreen target, recolored on the CPU and kept as a new texture, so the
 * mod ships no copies of base-game textures. Where nothing can be drawn (dedicated server), the plain base icon is used.
 */
struct FICSITPOWERARMOR_API FFPAIcons
{
	/** Makes every icon. Call once at startup, before anything asks for an icon. */
	static void Generate();

	/** An icon by key (see the table in FPAIcons.cpp), or the plain base-game icon if it couldn't be recolored. */
	static UTexture2D* Get(const TCHAR* Key);

	// Keys.
	static constexpr const TCHAR* Suit = TEXT("Suit");
	static constexpr const TCHAR* SuitMk2 = TEXT("SuitMk2");
	static constexpr const TCHAR* SuitMk3 = TEXT("SuitMk3");
	static constexpr const TCHAR* HoverThrusters = TEXT("HoverThrusters");
	static constexpr const TCHAR* HoverEfficiency = TEXT("HoverEfficiency");
	static constexpr const TCHAR* BoostJets = TEXT("BoostJets");
	static constexpr const TCHAR* SuitCell = TEXT("SuitCell");
	static constexpr const TCHAR* SuitCharger = TEXT("SuitCharger");
	static constexpr const TCHAR* ModuleRack = TEXT("ModuleRack");
	static constexpr const TCHAR* PowerManagement = TEXT("PowerManagement");
	static constexpr const TCHAR* BatteryCell = TEXT("BatteryCell");
	static constexpr const TCHAR* Capacitor = TEXT("Capacitor");
	static constexpr const TCHAR* FuelGenerator = TEXT("FuelGenerator");
	static constexpr const TCHAR* SprintServos = TEXT("SprintServos");
	static constexpr const TCHAR* StrideAssist = TEXT("StrideAssist");
	static constexpr const TCHAR* JumpBoosters = TEXT("JumpBoosters");
	static constexpr const TCHAR* JetpackThrusters = TEXT("JetpackThrusters");
	static constexpr const TCHAR* JetpackFuel = TEXT("JetpackFuel");
	static constexpr const TCHAR* JetpackRefill = TEXT("JetpackRefill");
	static constexpr const TCHAR* FallDampeners = TEXT("FallDampeners");
	static constexpr const TCHAR* ArmorPlating = TEXT("ArmorPlating");
	static constexpr const TCHAR* EnergyShield = TEXT("EnergyShield");
	static constexpr const TCHAR* AutoRepair = TEXT("AutoRepair");
	static constexpr const TCHAR* GasFilter = TEXT("GasFilter");
	static constexpr const TCHAR* RadiationShielding = TEXT("RadiationShielding");
};
