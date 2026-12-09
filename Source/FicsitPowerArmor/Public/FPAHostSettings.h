#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "FPAHostSettings.generated.h"

/**
 * The host's energy difficulty and item cost, sent to everyone who joins. In multiplayer the host's settings count for
 * these two: the server charges the suits and checks what things cost, so every player must see the same numbers.
 */
UCLASS()
class FICSITPOWERARMOR_API AFPAHostSettings : public AModSubsystem
{
	GENERATED_BODY()
public:
	AFPAHostSettings();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** This world's copy, or null before it was spawned (server) or reached this machine (client). */
	static AFPAHostSettings* Get(const UWorld* World);

	/** Server: takes over the host's settings. */
	void SetLevels(int32 InEnergyLevel, int32 InCostLevel);

	int32 GetEnergyLevel() const { return EnergyLevel; }
	int32 GetCostLevel() const { return CostLevel; }

private:
	UPROPERTY(Replicated)
	int32 EnergyLevel = 1;

	UPROPERTY(Replicated)
	int32 CostLevel = 1;
};
