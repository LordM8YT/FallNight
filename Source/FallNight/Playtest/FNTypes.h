// FallNight playtest: shared types for the Battle Royale match.

#pragma once

#include "CoreMinimal.h"
#include "FNTypes.generated.h"

UENUM(BlueprintType)
enum class EFNMatchPhase : uint8
{
	WaitingForPlayers,
	Countdown,
	InProgress,
	Ended
};

UENUM(BlueprintType)
enum class EFNItemType : uint8
{
	Weapon,
	Ammo,
	Shield,
	Med
};

UENUM(BlueprintType)
enum class EFNAmmoType : uint8
{
	Light,
	Heavy,
	Shells,
	Count UMETA(Hidden)
};

/** Loot rarity, as in other battle royales: grey, green, blue, purple, gold. */
UENUM(BlueprintType)
enum class EFNRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary,
	Count UMETA(Hidden)
};

/** One weapon type. Kept in code for the first playtest; can move to a DataTable without changing callers. */
USTRUCT(BlueprintType)
struct FFNWeaponDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EFNAmmoType AmmoType = EFNAmmoType::Light;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Damage = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HeadshotMultiplier = 1.75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ShotsPerSecond = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAutomatic = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MagSize = 30;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ReloadSeconds = 2.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RangeCm = 25000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpreadDegrees = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Pellets = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RecoilPitch = 0.45f;
	/** Soft path to a skeletal mesh shown in the hand and on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FSoftObjectPath Mesh;
};

USTRUCT(BlueprintType)
struct FFNWeaponSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName WeaponId;
	UPROPERTY(BlueprintReadOnly) int32 AmmoInMag = 0;
	UPROPERTY(BlueprintReadOnly) EFNRarity Rarity = EFNRarity::Common;

	bool IsEmpty() const { return WeaponId.IsNone(); }
};

USTRUCT(BlueprintType)
struct FFNZonePhase
{
	GENERATED_BODY()

	/** Radius at the end of this phase, as a fraction of the starting radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RadiusFraction = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WaitSeconds = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ShrinkSeconds = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float DamagePerSecond = 2.f;
};

namespace FNRarity
{
	FALLNIGHT_API FLinearColor Color(EFNRarity R);
	FALLNIGHT_API FString Name(EFNRarity R);
	/** Damage x1.00 .. x1.21 from common to legendary. */
	FALLNIGHT_API float DamageMult(EFNRarity R);
	/** Spread x1.00 .. x0.80 from common to legendary. */
	FALLNIGHT_API float SpreadMult(EFNRarity R);
	/** Weighted roll. Weights indexed by EFNRarity. */
	FALLNIGHT_API EFNRarity Roll(FRandomStream& Stream, const float (&Weights)[5]);
}

namespace FNWeapons
{
	/** All weapons in the first playtest. */
	FALLNIGHT_API const TArray<FFNWeaponDef>& All();
	FALLNIGHT_API const FFNWeaponDef* Find(FName Id);
}
