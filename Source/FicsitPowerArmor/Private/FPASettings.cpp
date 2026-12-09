#include "FPASettings.h"
#include "FPAContent.h"
#include "FPACosts.h"
#include "FPAHostSettings.h"
#include "FPAPowerArmor.h"
#include "FPAResearch.h"
#include "FicsitPowerArmorModule.h"
#include "FGCharacterPlayer.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/WidgetExtension/CP_Integer.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	const TCHAR* ModReference = TEXT("FicsitPowerArmor");

	const TCHAR* EnergyKey = TEXT("EnergyDifficulty");
	const TCHAR* SpeedKey = TEXT("SpeedReduction");
	const TCHAR* CostKey = TEXT("CostIncrease");
	const TCHAR* HudXKey = TEXT("HudHorizontal");
	const TCHAR* HudYKey = TEXT("HudVertical");

	FFPASettings CurrentSettings;
	FFPASettings::FShown ShownSettings;

	FFPASettings ReadSettings(const UWorld* World)
	{
		FFPASettings Settings;
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
		FConfigId ConfigId;
		ConfigId.ModReference = ModReference;
		const UConfigPropertySection* Root = ConfigManager ? ConfigManager->GetConfigurationRootSection(ConfigId) : nullptr;
		if (!Root)
		{
			return Settings;
		}
		auto Read = [Root](const TCHAR* Key, int32 Default)
		{
			const UConfigPropertyInteger* Property = Cast<UConfigPropertyInteger>(Root->SectionProperties.FindRef(Key));
			return Property ? Property->Value : Default;
		};
		// The file can be edited by hand, so the values are clamped here too.
		auto ReadShare = [&Read](const TCHAR* Key, double Default)
		{
			return FMath::Clamp(Read(Key, FMath::RoundToInt(Default * 100.0)), 0, 100) / 100.0;
		};
		Settings.EnergyLevel = FFPASettings::Clamp(Read(EnergyKey, Settings.EnergyLevel));
		Settings.SpeedLevel = FFPASettings::Clamp(Read(SpeedKey, Settings.SpeedLevel));
		Settings.CostLevel = FFPASettings::Clamp(Read(CostKey, Settings.CostLevel));
		Settings.HudPosition.X = ReadShare(HudXKey, Settings.HudPosition.X);
		Settings.HudPosition.Y = ReadShare(HudYKey, Settings.HudPosition.Y);
		return Settings;
	}
}

const FFPASettings& FFPASettings::Get()
{
	return CurrentSettings;
}

const FFPASettings::FShown& FFPASettings::GetShown()
{
	return ShownSettings;
}

float FFPASettings::FlightSpeed(float FullSpeed, int32 SpeedLevel)
{
	return FullSpeed > FFPAContent::BaseSprintSpeed
		? FMath::Lerp(FFPAContent::BaseSprintSpeed, FullSpeed, SpeedShare(SpeedLevel)) : FullSpeed;
}

void FFPASettings::Poll(const UWorld* World)
{
	if (!World)
	{
		return;
	}
	const FFPASettings Before = CurrentSettings;
	CurrentSettings = ReadSettings(World);
	if (CurrentSettings.EnergyLevel != Before.EnergyLevel || CurrentSettings.SpeedLevel != Before.SpeedLevel
		|| CurrentSettings.CostLevel != Before.CostLevel || CurrentSettings.HudPosition != Before.HudPosition)
	{
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Settings: energy difficulty %d (%.2fx use, %.2fx charging), speed reduction %d (%.0f%% of the extra speed), HUD at %.0f%%, %.0f%%"),
			CurrentSettings.EnergyLevel, EnergyUse(CurrentSettings.EnergyLevel), Charging(CurrentSettings.EnergyLevel),
			CurrentSettings.SpeedLevel, SpeedShare(CurrentSettings.SpeedLevel) * 100.f,
			CurrentSettings.HudPosition.X * 100.0, CurrentSettings.HudPosition.Y * 100.0);
	}
	// Energy difficulty and item cost are the host's: the server charges the suits and checks what things cost. A joined
	// player goes by their own settings only until the host's have arrived.
	int32 HostEnergyLevel = CurrentSettings.EnergyLevel;
	int32 HostCostLevel = CurrentSettings.CostLevel;
	if (AFPAHostSettings* Host = AFPAHostSettings::Get(World))
	{
		if (World->GetNetMode() == NM_Client)
		{
			HostEnergyLevel = Host->GetEnergyLevel();
			HostCostLevel = Host->GetCostLevel();
		}
		else
		{
			Host->SetLevels(HostEnergyLevel, HostCostLevel);
		}
	}
	static int32 LoggedHostCost = 0;
	if (World->GetNetMode() == NM_Client && HostCostLevel != LoggedHostCost)
	{
		LoggedHostCost = HostCostLevel;
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Host's settings: energy difficulty %d, item cost %d"), HostEnergyLevel, HostCostLevel);
	}
	FFPACosts::Update(World, HostCostLevel);

	// Nobody reads item texts on a dedicated server.
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FShown Wanted = ShownSettings;
	Wanted.SpeedLevel = CurrentSettings.SpeedLevel;
	APlayerController* PC = World->GetGameInstance() ? World->GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr;
	Wanted.EnergyLevel = HostEnergyLevel;
	if (PC && PC->GetPawn())
	{
		FKey Boost;
		AFPAPowerArmor::FindBoundKeys(PC, Wanted.ModuleKey, Wanted.ViewKey, Boost);
	}
	if (Wanted == ShownSettings)
	{
		return;
	}
	ShownSettings = Wanted;
	FFPAContent::RefreshDescriptions();
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		Research->GetDefaultObject<UFPAResearchSchematic>()->RefreshText();
	}
}

void FFPASettings::BuildConfiguration()
{
	UFPAModConfiguration* Config = GetMutableDefault<UFPAModConfiguration>();
	if (Config->RootSection)
	{
		return;
	}

	// SML's Blueprint property classes carry the menu widgets. Fall back to the plain classes if they ever move.
	UClass* SectionClass = LoadClass<UConfigPropertySection>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection.BP_ConfigPropertySection_C"));
	UClass* IntegerClass = LoadClass<UConfigPropertyInteger>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyInteger.BP_ConfigPropertyInteger_C"));
	if (!SectionClass || !IntegerClass)
	{
		UE_LOG(LogFicsitPowerArmor, Warning, TEXT("SML config property classes not found; using plain ones (section: %s, integer: %s)"),
			SectionClass ? TEXT("ok") : TEXT("missing"), IntegerClass ? TEXT("ok") : TEXT("missing"));
	}

	UConfigPropertySection* Root = NewObject<UConfigPropertySection>(Config,
		SectionClass ? SectionClass : UConfigPropertySection::StaticClass(), TEXT("RootSection"));
	// SML's classes default to one wide row that can only be edited from the main menu. We want a list that also works
	// from the pause menu (every setting is read again once a second).
	Root->bRequiresWorldReload = false;
	if (UCP_Section* Section = Cast<UCP_Section>(Root))
	{
		Section->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
	}

	auto AddNumber = [Root, IntegerClass](ECP_IntegerWidgetType Widget, const TCHAR* Key, const FText& Name, const FText& Tooltip, int32 Default, int32 Min, int32 Max)
	{
		UConfigPropertyInteger* Property = NewObject<UConfigPropertyInteger>(Root,
			IntegerClass ? IntegerClass : UConfigPropertyInteger::StaticClass(), Key);
		Property->DisplayName = Name;
		Property->Tooltip = Tooltip;
		Property->bRequiresWorldReload = false;
		Property->DefaultValue = Default;
		Property->Value = Default;
		if (UCP_Integer* Ranged = Cast<UCP_Integer>(Property))
		{
			Ranged->WidgetType = Widget;
			Ranged->MinValue = Min;
			Ranged->MaxValue = Max;
		}
		Root->SectionProperties.Add(Key, Property);
	};
	const FFPASettings Defaults;
	AddNumber(ECP_IntegerWidgetType::CPI_Slider, EnergyKey,
		LOCTEXT("CfgEnergyName", "Energy difficulty (1 = normal)"),
		LOCTEXT("CfgEnergyTooltip",
			"How hard it is to keep the suit powered. 1 is the normal balance.\n"
			"Each step up makes every module use 10% more energy and the suit charge 5% slower.\n"
			"At 10, modules use 1.9x the energy and the suit charges at 55%.\n"
			"In multiplayer, the host's setting counts for everyone."),
		Defaults.EnergyLevel, MinLevel, MaxLevel);
	AddNumber(ECP_IntegerWidgetType::CPI_Slider, SpeedKey,
		LOCTEXT("CfgSpeedName", "Speed reduction (1 = full speed)"),
		LOCTEXT("CfgSpeedTooltip",
			"Slows down the suit's walking, sprinting and flying. 1 is full speed.\n"
			"Each step up takes off 10% of the speed the suit adds. At 10, you move a little faster than without the suit.\n"
			"Jumps, the Jetpack and Boost Jets stay the same."),
		Defaults.SpeedLevel, MinLevel, MaxLevel);
	AddNumber(ECP_IntegerWidgetType::CPI_Slider, CostKey,
		LOCTEXT("CfgCostName", "Item cost (1 = normal)"),
		LOCTEXT("CfgCostTooltip",
			"How many items the suit, its modules, its HUB milestones and its MAM research need. 1 is the normal cost.\n"
			"Each step up adds 50% more of the same items. At 10, everything needs 5.5x the items.\n"
			"Also raises the costs of FICSIT Exosuit Cheap, if you use it. What you already made or unlocked stays yours.\n"
			"In multiplayer, the host's setting counts for everyone."),
		Defaults.CostLevel, MinLevel, MaxLevel);
	// Number boxes that can be dragged or typed in: SML's slider is too short to hit every value from 0 to 100.
	AddNumber(ECP_IntegerWidgetType::CPI_Spinbox, HudXKey,
		LOCTEXT("CfgHudXName", "Energy bar: left to right"),
		LOCTEXT("CfgHudXTooltip", "Where the suit's energy bar sits on the screen. 0 is the left edge, 100 the right edge.\nClick the number to type one, or drag it."),
		FMath::RoundToInt(Defaults.HudPosition.X * 100.0), 0, 100);
	AddNumber(ECP_IntegerWidgetType::CPI_Spinbox, HudYKey,
		LOCTEXT("CfgHudYName", "Energy bar: top to bottom"),
		LOCTEXT("CfgHudYTooltip", "Where the suit's energy bar sits on the screen. 0 is the top edge, 100 the bottom edge.\nClick the number to type one, or drag it."),
		FMath::RoundToInt(Defaults.HudPosition.Y * 100.0), 0, 100);

	Config->RootSection = Root;
}

UFPAModConfiguration::UFPAModConfiguration()
{
	ConfigId.ModReference = ModReference;
	DisplayName = LOCTEXT("CfgName", "FICSIT Exosuit");
	Description = LOCTEXT("CfgDescription", "Energy difficulty, suit speed, item costs, and where the energy bar sits. Changes apply right away.");
}

#undef LOCTEXT_NAMESPACE
