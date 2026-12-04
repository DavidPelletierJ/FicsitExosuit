#pragma once

#include "CoreMinimal.h"

/** Native hooks into the game. SML hooks only work in the packaged game, so these are installed outside the editor only. */
struct FFPAHooks
{
	static void Install();
};
