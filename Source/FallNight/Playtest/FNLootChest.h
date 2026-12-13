// FallNight playtest: a loot chest (military crate with a lid). Glows until opened; opening throws out a weapon
// (uncommon or better), matching ammo and a medkit or shield cells, like chests in other battle royales.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNLootChest.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UCLASS()
class FALLNIGHT_API AFNLootChest : public AActor
{
	GENERATED_BODY()

public:
	AFNLootChest();

	UPROPERTY(ReplicatedUsing=OnRep_Opened, BlueprintReadOnly, Category="Loot") bool bOpened = false;

	/** Server: open the chest and spawn its loot. Seed keeps it the same for everyone in the match. */
	void Open(AActor* Opener);
	int32 Seed = 0;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION() void OnRep_Opened();
	UFUNCTION(NetMulticast, Reliable) void MulticastOpened();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

	float LidAngle = 0.f;
	float GlowTime = 0.f;
};
