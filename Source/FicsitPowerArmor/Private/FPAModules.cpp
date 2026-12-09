#include "FPAModules.h"
#include "FPAContent.h"
#include "FPAHostSettings.h"
#include "FPAResearch.h"
#include "FPASettings.h"
#include "Engine/World.h"
#include "TimerManager.h"

UFPAGameInstanceModule::UFPAGameInstanceModule()
{
	bRootModule = true;
	ModConfigurations.Add(UFPAModConfiguration::StaticClass());
}

void UFPAGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		FFPAContent::InitializeDefaults();
		// SML registers the settings in Super, so they must exist by then.
		FFPASettings::BuildConfiguration();
	}
	Super::DispatchLifecycleEvent(Phase);
}

void UFPAGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	Super::DispatchLifecycleEvent(Phase);
	UWorld* World = GetWorld();
	if (Phase == ELifecyclePhase::INITIALIZATION && World)
	{
		PollSettings();
		FTimerHandle Timer;
		World->GetTimerManager().SetTimer(Timer, this, &UFPAGameWorldModule::PollSettings, 1.f, true);
	}
}

void UFPAGameWorldModule::PollSettings()
{
	FFPASettings::Poll(GetWorld());
}

UFPAGameWorldModule::UFPAGameWorldModule()
{
	bRootModule = true;
	ModSubsystems.Add(AFPAHostSettings::StaticClass());
	mSchematics.Add(UFPASchematic_PowerArmor::StaticClass());
	mSchematics.Add(UFPASchematic_PowerArmorMk2::StaticClass());
	mSchematics.Add(UFPASchematic_PowerArmorMk3::StaticClass());
	// The trees bring its research schematics along (SML registers the schematics of its nodes).
	for (const TSubclassOf<UFPAResearchTreeBase>& Tree : UFPAResearchTreeBase::GetAll())
	{
		mResearchTrees.Add(Tree);
	}
}
