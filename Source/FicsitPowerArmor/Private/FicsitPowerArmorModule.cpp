#include "FicsitPowerArmorModule.h"
#include "FPAHooks.h"

DEFINE_LOG_CATEGORY(LogFicsitPowerArmor);

void FFicsitPowerArmorModule::StartupModule()
{
	// SML native hooks only work in the packaged game, not in the editor.
#if !WITH_EDITOR
	FFPAHooks::Install();
#endif
}

void FFicsitPowerArmorModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FFicsitPowerArmorModule, FicsitPowerArmor)
