#pragma once

#include "CoreMinimal.h"

/**
 * The cost setting (FFPASettings::CostLevel): more of the same items for the suit's recipes, milestones and research.
 * It multiplies the costs found when the first save loads. By then addons that change them (FICSIT Exosuit Cheap does
 * so while the game starts) are done, so the setting works on top of theirs.
 */
struct FFPACosts
{
	/** Brings every cost in line with the level. Cheap when nothing changed: called with each settings poll. */
	static void Update(const UWorld* World, int32 CostLevel);
};
