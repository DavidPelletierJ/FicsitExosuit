#include "FPAHostSettings.h"
#include "FPASettings.h"
#include "Net/UnrealNetwork.h"
#include "Subsystem/SubsystemActorManager.h"

AFPAHostSettings::AFPAHostSettings()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
	// Every player needs it, wherever they are on the map.
	bAlwaysRelevant = true;
}

void AFPAHostSettings::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPAHostSettings, EnergyLevel);
	DOREPLIFETIME(AFPAHostSettings, CostLevel);
}

AFPAHostSettings* AFPAHostSettings::Get(const UWorld* World)
{
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	return Manager ? Manager->GetSubsystemActor<AFPAHostSettings>() : nullptr;
}

void AFPAHostSettings::SetLevels(int32 InEnergyLevel, int32 InCostLevel)
{
	if (!HasAuthority())
	{
		return;
	}
	EnergyLevel = FFPASettings::Clamp(InEnergyLevel);
	CostLevel = FFPASettings::Clamp(InCostLevel);
}
