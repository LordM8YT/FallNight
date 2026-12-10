// FallNight playtest: local (non-replicated) zone wall that follows AFNGameState.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNZoneVisual.generated.h"

class UStaticMeshComponent;

UCLASS(NotPlaceable)
class FALLNIGHT_API AFNZoneVisual : public AActor
{
	GENERATED_BODY()

public:
	AFNZoneVisual();
	virtual void Tick(float DeltaSeconds) override;

	/** Translucent, two-sided wall material. Without it the wall is hidden. */
	UPROPERTY(EditAnywhere, Category="Zone") FSoftObjectPath WallMaterial = FSoftObjectPath(TEXT("/Game/FallNight/Playtest/M_FN_ZoneWall.M_FN_ZoneWall"));
	UPROPERTY(EditAnywhere, Category="Zone") float WallHeight = 60000.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Wall;
	bool bHasMaterial = false;
};
