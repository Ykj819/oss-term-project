// Keeps an asset loaded from code (TSoftObjectPtr::LoadSynchronous / LoadObject) alive for the whole game.
// A soft pointer does not keep its asset: in a packaged game nothing else references these anims, so the garbage
// collector unloaded them after a while and attacks / rolls stopped playing (2026-12-06). In the editor they stay
// loaded anyway, so nothing is rooted there (rooting would block deleting / reimporting the asset).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

template <typename T>
T* KeepLoaded(T* Object)
{
	if (Object && !GIsEditor && !Object->IsRooted())
	{
		Object->AddToRoot();
	}
	return Object;
}
