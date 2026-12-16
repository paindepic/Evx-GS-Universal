#pragma once

#include "Athena/FortPlayerPawnAthena.h"
#include "Math/Vector.h"

// Test double of the engine trace call: tests set bTraceHit and TraceActor.
class UKismetSystemLibrary
{
public:
    static inline bool bTraceHit = false;
    static inline UObject* TraceActor = nullptr;

    static bool LineTraceSingle(AFortPlayerPawnAthena*, const FVector&, const FVector& End, int32_t, bool, bool, FVector& OutImpactPoint,
        UObject*& OutActor, UObject*& OutComponent, FVector* OutImpactNormal = nullptr)
    {
        OutImpactPoint = End;
        OutActor = bTraceHit ? TraceActor : nullptr;
        OutComponent = nullptr;
        if (OutImpactNormal)
        {
            *OutImpactNormal = FVector(0.0f, 0.0f, 0.0f);
        }
        return bTraceHit;
    }
};
