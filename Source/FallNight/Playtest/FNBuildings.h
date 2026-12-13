// FallNight playtest: sizes of the generated Sildholmen town houses (Saved/Playtest/island/island3.py, out3/variants.json),
// so code can find floors, stairs and free spots inside them (loot, chests, stair test).

#pragma once

#include "CoreMinimal.h"

class AStaticMeshActor;

struct FFNBuildingVariant
{
	float W = 0.f;     // metres, along local X
	float D = 0.f;     // metres, along local Y
	int32 Floors = 0;
	float FH = 3.5f;   // storey height in metres
};

namespace FNBuildings
{
	/** Size of a generated house mesh (SM_FN_Oy3b_/Oy3c_Bygg_*), or null. */
	FALLNIGHT_API const FFNBuildingVariant* Find(const AStaticMeshActor* Actor);
	/** Local building point in metres (X, Y as in island2.py hall(), Z up) to world space. */
	FALLNIGHT_API FVector ToWorld(const AStaticMeshActor* Actor, float X, float Y, float Z);
}
