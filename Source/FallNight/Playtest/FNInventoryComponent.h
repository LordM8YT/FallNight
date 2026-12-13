// FallNight playtest: two weapon slots, reserve ammo, medkits and shield cells. Server-authoritative.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FNTypes.h"
#include "FNInventoryComponent.generated.h"

DECLARE_MULTICAST_DELEGATE(FFNOnInventoryChanged);

UENUM(BlueprintType)
enum class EFNInventoryAction : uint8
{
	None,
	Reloading,
	UsingMed,
	UsingShield
};

UCLASS(ClassGroup=(FallNight), meta=(BlueprintSpawnableComponent))
class FALLNIGHT_API UFNInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFNInventoryComponent();

	static constexpr int32 NumSlots = 2;

	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") TArray<FFNWeaponSlot> Slots;
	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") int32 ActiveSlot = 0;
	/** Indexed by EFNAmmoType. Owner only. */
	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") TArray<int32> Ammo;
	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") int32 Meds = 0;
	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") int32 ShieldCells = 0;
	/** What the player is busy with. Everyone sees it (for animation). */
	UPROPERTY(ReplicatedUsing=OnRep_Inventory, BlueprintReadOnly, Category="Inventory") EFNInventoryAction Action = EFNInventoryAction::None;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Inventory") float ActionEndServerTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Inventory") float ActionDuration = 0.f;

	UPROPERTY(EditAnywhere, Category="Inventory") int32 MaxMeds = 6;
	UPROPERTY(EditAnywhere, Category="Inventory") int32 MaxShieldCells = 6;
	UPROPERTY(EditAnywhere, Category="Inventory") float MedHeal = 35.f;
	UPROPERTY(EditAnywhere, Category="Inventory") float MedSeconds = 3.f;
	UPROPERTY(EditAnywhere, Category="Inventory") float ShieldPerCell = 25.f;
	UPROPERTY(EditAnywhere, Category="Inventory") float ShieldSeconds = 2.5f;

	FFNOnInventoryChanged OnInventoryChanged;

	static int32 MaxAmmo(EFNAmmoType Type);

	const FFNWeaponDef* GetActiveWeaponDef() const;
	FName GetActiveWeaponId() const;
	EFNRarity GetActiveRarity() const;
	int32 GetActiveMag() const;
	int32 GetAmmo(EFNAmmoType Type) const;
	bool HasAnyWeapon() const;

	// ---- Server only ----
	void ServerClear();
	/** Puts the weapon in an empty slot, or replaces the active one. OutReplaced is the slot that was dropped (may be empty). */
	void AddWeapon(FName WeaponId, int32 MagAmmo, FFNWeaponSlot& OutReplaced, EFNRarity Rarity = EFNRarity::Common);
	/** Returns how many were taken. */
	int32 AddAmmo(EFNAmmoType Type, int32 Amount);
	int32 AddMeds(int32 Amount);
	int32 AddShieldCells(int32 Amount);
	bool ConsumeRound();
	void SetActiveSlot(int32 Slot);
	void StartReload();
	void StartUse(EFNInventoryAction UseAction);
	void CancelAction();
	bool IsBusy() const { return Action != EFNInventoryAction::None; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION() void OnRep_Inventory();
	void Changed();
	void BeginAction(EFNInventoryAction NewAction, float Seconds);
	void FinishAction();
	float ServerNow() const;

	FTimerHandle ActionTimer;
};
