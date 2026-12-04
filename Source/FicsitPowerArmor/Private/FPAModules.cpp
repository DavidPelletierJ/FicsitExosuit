#include "FPAModules.h"
#include "FPAContent.h"

UFPAGameInstanceModule::UFPAGameInstanceModule()
{
	bRootModule = true;
}

void UFPAGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		FFPAContent::InitializeDefaults();
	}
	Super::DispatchLifecycleEvent(Phase);
}

UFPAGameWorldModule::UFPAGameWorldModule()
{
	bRootModule = true;
	mSchematics.Add(UFPASchematic_PowerArmor::StaticClass());
}
