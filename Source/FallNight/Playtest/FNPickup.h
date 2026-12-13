// FallNight playtest: replicated item on the ground.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNTypes.h"
#include "FNPickup.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class URotatingMovementComponent;
class UPointLightComponent;

USTRUCT(BlueprintType)
struct FFNPickupData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EFNItemType Type = EFNItemType::Ammo;
	/** Weapons only. */
	UPROPERTY(BlueprintReadOnly) FName WeaponId;
	/** Ammo only. */
	UPROPERTY(BlueprintReadOnly) EFNAmmoType AmmoType = EFNAmmoType::Light;
	/** Rounds in the magazine for weapons, count for everything else. */
	UPROPERTY(BlueprintReadOnly) int32 Amount = 0;
	/** Weapons only. */
	UPROPERTY(BlueprintReadOnly) EFNRarity Rarity = EFNRarity::Common;

	FString GetLabel() const;
};

UCLASS()
class FALLNIGHT_API AFNPickup : public AActor
{
	GENERATED_BODY()

public:
	AFNPickup();

	UPROPERTY(ReplicatedUsing=OnRep_Data, BlueprintReadOnly, Category="Pickup") FFNPickupData Data;

	/** Server: spawn a pickup on the ground near Location. */
	static AFNPickup* SpawnPickup(UWorld* World, const FFNPickupData& InData, const FVector& Location);

	/** Server: change what this pickup holds (after a partial pickup). */
	void SetData(const FFNPickupData& InData);

	static FString AmmoName(EFNAmmoType Type);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION() void OnRep_Data();
	void ApplyVisual();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ItemMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> WeaponMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<URotatingMovementComponent> Spin;
	/** Rarity glow under weapons. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;
};
