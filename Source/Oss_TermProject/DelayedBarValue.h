// Delayed "damage trail" value for HUD bars: after a drop it holds, then drains toward the real value; a rise snaps.
// Driven by real time, so it can be polled from Slate attribute lambdas (any number of times per frame).

#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

struct FDelayedBarValue
{
	/** Seconds the trail stays put after a new drop */
	double Hold = 0.7;
	/** Minimum drain speed (value units / s) */
	float MinRate = 30.f;
	/** Extra drain speed per unit of gap (closes big gaps faster) */
	float CatchUp = 2.5f;

	/** Returns the trail value (>= Target) for this moment */
	float Update(float Target)
	{
		const double Now = FPlatformTime::Seconds();
		const float Dt = LastTime > 0.0 ? static_cast<float>(FMath::Min(Now - LastTime, 0.1)) : 0.f;
		LastTime = Now;
		if (Value < 0.f || Target >= Value)
		{
			Value = Target;					// first frame / healed: no trail
		}
		else if (Target < PrevTarget)
		{
			HoldUntil = Now + Hold;			// new damage: hold the trail where it is
		}
		PrevTarget = Target;
		if (Now > HoldUntil && Value > Target)
		{
			Value = FMath::Max(Target, Value - FMath::Max(MinRate, (Value - Target) * CatchUp) * Dt);
		}
		return Value;
	}

private:
	float Value = -1.f;
	float PrevTarget = -1.f;
	double HoldUntil = 0.0;
	double LastTime = 0.0;
};
