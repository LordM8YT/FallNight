// FallNight playtest: a place where the server may roll loot at match start.
// Actors tagged LootSpawn or LootSpawn_High are used the same way.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNLootPoint.generated.h"

UCLASS()
class FALLNIGHT_API AFNLootPoint : public AActor
{
	GENERATED_BODY()

public:
	AFNLootPoint();

	/** 0 = normal, 1 = high (more rifles and snipers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(ClampMin=0, ClampMax=1)) int32 Tier = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(ClampMin=0, ClampMax=1)) float SpawnChance = 0.85f;
};
