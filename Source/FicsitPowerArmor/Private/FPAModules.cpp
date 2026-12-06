#include "FPAModules.h"
#include "FPAContent.h"
#include "FPAResearch.h"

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
	mSchematics.Add(UFPASchematic_PowerArmorMk2::StaticClass());
	mSchematics.Add(UFPASchematic_PowerArmorMk3::StaticClass());
	// The trees bring its research schematics along (SML registers the schematics of its nodes).
	for (const TSubclassOf<UFPAResearchTreeBase>& Tree : UFPAResearchTreeBase::GetAll())
	{
		mResearchTrees.Add(Tree);
	}
}
