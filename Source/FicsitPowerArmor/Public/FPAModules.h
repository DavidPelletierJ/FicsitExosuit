#pragma once

#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "FPAModules.generated.h"

/** Root game instance module: fills in content defaults. Found by SML automatically because bRootModule is set. */
UCLASS()
class FICSITPOWERARMOR_API UFPAGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UFPAGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

/** Root game world module: registers the mod's schematics with the game and keeps the settings current. */
UCLASS()
class FICSITPOWERARMOR_API UFPAGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	UFPAGameWorldModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	void PollSettings();
};
