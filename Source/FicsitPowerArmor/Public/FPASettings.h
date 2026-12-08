#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Configuration/ModConfiguration.h"
#include "FPASettings.generated.h"

/** The mod's settings, as set in the Mods menu on this machine, and the numbers they stand for. */
struct FICSITPOWERARMOR_API FFPASettings
{
	static constexpr int32 MinLevel = 1;
	static constexpr int32 MaxLevel = 10;

	/** 1 (the normal balance) to 10: modules use more energy and the suit charges slower. In multiplayer, the host's counts. */
	int32 EnergyLevel = MinLevel;

	/** 1 (full speed) to 10: how much of the suit's extra speed is held back. Each player's own. */
	int32 SpeedLevel = MinLevel;

	/** 1 (normal) to 10: recipes, milestones and research need more of the same items (FFPACosts). */
	int32 CostLevel = MinLevel;

	/** Where the energy bar sits, as shares of the screen: 0,0 is the top left corner, 1,1 the bottom right. */
	FVector2D HudPosition = FVector2D(0.02, 0.7);

	/** The settings as of the last Poll. */
	static const FFPASettings& Get();

	/** What item, research and module texts are written with. */
	struct FShown
	{
		int32 EnergyLevel = MinLevel;
		int32 SpeedLevel = MinLevel;
		/** Keys named in the suit's description. Invalid if the player cleared the binding. */
		FKey ModuleKey = EKeys::K;
		FKey ViewKey = EKeys::L;

		bool operator==(const FShown&) const = default;
	};
	static const FShown& GetShown();

	/** Reads the settings again, and rewrites the texts if something they mention changed. Called once a second in a game. */
	static void Poll(const UWorld* World);

	/** Multiplier on every module's energy use: +10% per level. */
	static float EnergyUse(int32 EnergyLevel) { return 1.f + 0.1f * (Clamp(EnergyLevel) - 1); }

	/** Multiplier on the suit's charging (built-in charger, Capacitors, Fuel Generator): -5% per level. */
	static float Charging(int32 EnergyLevel) { return 1.f - 0.05f * (Clamp(EnergyLevel) - 1); }

	/** Multiplier on every item amount in the suit's recipes, milestones and research: +50% per level, 5.5x at most. */
	static float CostFactor(int32 CostLevel) { return 1.f + 0.5f * (Clamp(CostLevel) - 1); }

	/** Share of the suit's extra speed that is left: -10% per level. */
	static float SpeedShare(int32 SpeedLevel) { return 1.f - 0.1f * (Clamp(SpeedLevel) - 1); }

	/** Top flying speed at this level. It goes down towards a normal sprint, never below it, so flying stays usable. */
	static float FlightSpeed(float FullSpeed, int32 SpeedLevel);

	static int32 Clamp(int32 Level) { return FMath::Clamp(Level, MinLevel, MaxLevel); }

	/** Fills in the Mods menu page using SML's own property classes, so it gets SML's sliders. Before SML registers it. */
	static void BuildConfiguration();
};

/** The mod's page in the Mods menu. Built in C++ (see FFPASettings::BuildConfiguration), so it needs no editor-made asset. */
UCLASS()
class FICSITPOWERARMOR_API UFPAModConfiguration : public UModConfiguration
{
	GENERATED_BODY()
public:
	UFPAModConfiguration();
};
