// FallNight playtest: short-lived local bullet tracer (cosmetic, never replicated).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNTracer.generated.h"

class UStaticMeshComponent;

UCLASS(NotPlaceable)
class FALLNIGHT_API AFNTracer : public AActor
{
	GENERATED_BODY()

public:
	AFNTracer();

	/** Spawns a thin glowing streak from Start to End that fades out quickly. */
	static void Spawn(UWorld* World, const FVector& Start, const FVector& End);

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Streak;
	float Age = 0.f;
	float Thickness = 0.025f;
	float LengthScale = 1.f;
};
