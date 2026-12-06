#include "FicsitPowerArmorModule.h"
#include "FPAHooks.h"
#include "Engine/AssetManager.h"
#include "Input/FGChildInputMappingContext.h"

DEFINE_LOG_CATEGORY(LogFicsitPowerArmor);

void FFicsitPowerArmorModule::StartupModule()
{
	// SML native hooks only work in the packaged game, not in the editor.
#if !WITH_EDITOR
	FFPAHooks::Install();
#endif

	// The game finds the key sections of Options > Controls > Keybinds as FGChildInputMappingContext primary assets,
	// but only scans its own Inputs folder. Add ours (Content/Input) so the "FICSIT Power Armor" section shows up.
	UAssetManager::CallOrRegister_OnAssetManagerCreated(FSimpleMulticastDelegate::FDelegate::CreateLambda([]()
	{
		const int32 Found = UAssetManager::Get().ScanPathForPrimaryAssets(FPrimaryAssetType(TEXT("FGChildInputMappingContext")),
			TEXT("/FicsitPowerArmor/Input"), UFGChildInputMappingContext::StaticClass(), false);
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Key binding contexts found: %d"), Found);
	}));
}

void FFicsitPowerArmorModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FFicsitPowerArmorModule, FicsitPowerArmor)
