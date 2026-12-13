#include "FNInventoryComponent.h"

#include "FNHealthComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UFNInventoryComponent::UFNInventoryComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
	Slots.SetNum(NumSlots);
	Ammo.SetNumZeroed(static_cast<int32>(EFNAmmoType::Count));
}

void UFNInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFNInventoryComponent, Slots);
	DOREPLIFETIME(UFNInventoryComponent, ActiveSlot);
	DOREPLIFETIME(UFNInventoryComponent, Action);
	DOREPLIFETIME_CONDITION(UFNInventoryComponent, Ammo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UFNInventoryComponent, Meds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UFNInventoryComponent, ShieldCells, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UFNInventoryComponent, ActionEndServerTime, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UFNInventoryComponent, ActionDuration, COND_OwnerOnly);
}

int32 UFNInventoryComponent::MaxAmmo(EFNAmmoType Type)
{
	switch (Type)
	{
	case EFNAmmoType::Light: return 180;
	case EFNAmmoType::Heavy: return 120;
	case EFNAmmoType::Shells: return 40;
	default: return 0;
	}
}

const FFNWeaponDef* UFNInventoryComponent::GetActiveWeaponDef() const
{
	return Slots.IsValidIndex(ActiveSlot) ? FNWeapons::Find(Slots[ActiveSlot].WeaponId) : nullptr;
}

EFNRarity UFNInventoryComponent::GetActiveRarity() const
{
	return Slots.IsValidIndex(ActiveSlot) ? Slots[ActiveSlot].Rarity : EFNRarity::Common;
}

FName UFNInventoryComponent::GetActiveWeaponId() const
{
	return Slots.IsValidIndex(ActiveSlot) ? Slots[ActiveSlot].WeaponId : NAME_None;
}

int32 UFNInventoryComponent::GetActiveMag() const
{
	return Slots.IsValidIndex(ActiveSlot) ? Slots[ActiveSlot].AmmoInMag : 0;
}

int32 UFNInventoryComponent::GetAmmo(EFNAmmoType Type) const
{
	const int32 Index = static_cast<int32>(Type);
	return Ammo.IsValidIndex(Index) ? Ammo[Index] : 0;
}

bool UFNInventoryComponent::HasAnyWeapon() const
{
	for (const FFNWeaponSlot& Slot : Slots)
	{
		if (!Slot.IsEmpty())
		{
			return true;
		}
	}
	return false;
}

float UFNInventoryComponent::ServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	const AGameStateBase* GS = World->GetGameState();
	return GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UFNInventoryComponent::Changed()
{
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnInventoryChanged.Broadcast();
}

void UFNInventoryComponent::OnRep_Inventory()
{
	OnInventoryChanged.Broadcast();
}

void UFNInventoryComponent::ServerClear()
{
	CancelAction();
	Slots.Reset();
	Slots.SetNum(NumSlots);
	ActiveSlot = 0;
	Ammo.Reset();
	Ammo.SetNumZeroed(static_cast<int32>(EFNAmmoType::Count));
	Meds = 0;
	ShieldCells = 0;
	Changed();
}

void UFNInventoryComponent::AddWeapon(FName WeaponId, int32 MagAmmo, FFNWeaponSlot& OutReplaced, EFNRarity Rarity)
{
	OutReplaced = FFNWeaponSlot();
	const FFNWeaponDef* Def = FNWeapons::Find(WeaponId);
	if (!Def)
	{
		return;
	}
	CancelAction();
	int32 Target = INDEX_NONE;
	if (Slots.IsValidIndex(ActiveSlot) && Slots[ActiveSlot].IsEmpty())
	{
		Target = ActiveSlot;
	}
	for (int32 i = 0; Target == INDEX_NONE && i < Slots.Num(); ++i)
	{
		if (Slots[i].IsEmpty())
		{
			Target = i;
		}
	}
	if (Target == INDEX_NONE)
	{
		Target = ActiveSlot;
		OutReplaced = Slots[Target];
	}
	Slots[Target].WeaponId = WeaponId;
	Slots[Target].AmmoInMag = FMath::Clamp(MagAmmo, 0, Def->MagSize);
	Slots[Target].Rarity = Rarity;
	ActiveSlot = Target;
	Changed();
}

int32 UFNInventoryComponent::AddAmmo(EFNAmmoType Type, int32 Amount)
{
	const int32 Index = static_cast<int32>(Type);
	if (!Ammo.IsValidIndex(Index) || Amount <= 0)
	{
		return 0;
	}
	const int32 Taken = FMath::Clamp(MaxAmmo(Type) - Ammo[Index], 0, Amount);
	if (Taken > 0)
	{
		Ammo[Index] += Taken;
		Changed();
	}
	return Taken;
}

int32 UFNInventoryComponent::AddMeds(int32 Amount)
{
	const int32 Taken = FMath::Clamp(MaxMeds - Meds, 0, Amount);
	if (Taken > 0)
	{
		Meds += Taken;
		Changed();
	}
	return Taken;
}

int32 UFNInventoryComponent::AddShieldCells(int32 Amount)
{
	const int32 Taken = FMath::Clamp(MaxShieldCells - ShieldCells, 0, Amount);
	if (Taken > 0)
	{
		ShieldCells += Taken;
		Changed();
	}
	return Taken;
}

bool UFNInventoryComponent::ConsumeRound()
{
	if (!Slots.IsValidIndex(ActiveSlot) || Slots[ActiveSlot].IsEmpty() || Slots[ActiveSlot].AmmoInMag <= 0 || Action == EFNInventoryAction::Reloading)
	{
		return false;
	}
	// Shooting cancels healing.
	if (IsBusy())
	{
		CancelAction();
	}
	Slots[ActiveSlot].AmmoInMag--;
	Changed();
	return true;
}

void UFNInventoryComponent::SetActiveSlot(int32 Slot)
{
	if (!Slots.IsValidIndex(Slot) || Slot == ActiveSlot)
	{
		return;
	}
	CancelAction();
	ActiveSlot = Slot;
	Changed();
}

void UFNInventoryComponent::StartReload()
{
	const FFNWeaponDef* Def = GetActiveWeaponDef();
	if (!Def || IsBusy() || GetActiveMag() >= Def->MagSize || GetAmmo(Def->AmmoType) <= 0)
	{
		return;
	}
	BeginAction(EFNInventoryAction::Reloading, Def->ReloadSeconds);
}

void UFNInventoryComponent::StartUse(EFNInventoryAction UseAction)
{
	if (IsBusy())
	{
		return;
	}
	const UFNHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UFNHealthComponent>() : nullptr;
	if (!Health || Health->bDead)
	{
		return;
	}
	if (UseAction == EFNInventoryAction::UsingMed && Meds > 0 && Health->Health < Health->MaxHealth)
	{
		BeginAction(UseAction, MedSeconds);
	}
	else if (UseAction == EFNInventoryAction::UsingShield && ShieldCells > 0 && Health->Shield < Health->MaxShield)
	{
		BeginAction(UseAction, ShieldSeconds);
	}
}

void UFNInventoryComponent::BeginAction(EFNInventoryAction NewAction, float Seconds)
{
	Action = NewAction;
	ActionDuration = Seconds;
	ActionEndServerTime = ServerNow() + Seconds;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ActionTimer, this, &UFNInventoryComponent::FinishAction, Seconds, false);
	}
	Changed();
}

void UFNInventoryComponent::CancelAction()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActionTimer);
	}
	if (Action != EFNInventoryAction::None)
	{
		Action = EFNInventoryAction::None;
		ActionEndServerTime = 0.f;
		Changed();
	}
}

void UFNInventoryComponent::FinishAction()
{
	const EFNInventoryAction Done = Action;
	Action = EFNInventoryAction::None;
	ActionEndServerTime = 0.f;

	UFNHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UFNHealthComponent>() : nullptr;
	switch (Done)
	{
	case EFNInventoryAction::Reloading:
		if (const FFNWeaponDef* Def = GetActiveWeaponDef())
		{
			const int32 Index = static_cast<int32>(Def->AmmoType);
			const int32 Moved = FMath::Min(Def->MagSize - Slots[ActiveSlot].AmmoInMag, Ammo[Index]);
			Slots[ActiveSlot].AmmoInMag += Moved;
			Ammo[Index] -= Moved;
		}
		break;
	case EFNInventoryAction::UsingMed:
		if (Health && Meds > 0)
		{
			Meds--;
			Health->Heal(MedHeal, 0.f);
		}
		break;
	case EFNInventoryAction::UsingShield:
		if (Health && ShieldCells > 0)
		{
			ShieldCells--;
			Health->Heal(0.f, ShieldPerCell);
		}
		break;
	default:
		break;
	}
	Changed();
}
