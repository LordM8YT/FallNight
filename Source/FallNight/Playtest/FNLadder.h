// FallNight playtest: a network-safe ladder. The climb itself lives in UFNMovementComponent,
// so it is predicted on the owning client and replayed on the server like any other movement.
// Place it with the climber's side facing -X (walk along +X into the ladder). Height in cm.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNLadder.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class FALLNIGHT_API AFNLadder : public AActor
{
	GENERATED_BODY()

public:
	AFNLadder();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder", meta=(ClampMin=100)) float Height = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder") float Width = 60.f;
	/** Draw rails and rungs. Turn off when the ladder is part of a mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder") bool bShowRungs = true;

	float GetBottomZ() const { return GetActorLocation().Z; }
	float GetTopZ() const { return GetActorLocation().Z + Height; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	void Rebuild();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Parts;
};
