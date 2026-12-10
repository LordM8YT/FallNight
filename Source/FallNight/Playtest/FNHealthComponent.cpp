#include "FNHealthComponent.h"

#include "Net/UnrealNetwork.h"

UFNHealthComponent::UFNHealthComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UFNHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFNHealthComponent, Health);
	DOREPLIFETIME(UFNHealthComponent, Shield);
	DOREPLIFETIME(UFNHealthComponent, bDead);
	DOREPLIFETIME(UFNHealthComponent, bCanTakeDamage);
}

float UFNHealthComponent::ApplyDamage(float Amount, AController* Instigator, FName WeaponId, bool bHeadshot, bool bIgnoreShield)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bDead || !bCanTakeDamage || Amount <= 0.f)
	{
		return 0.f;
	}
	float Remaining = Amount;
	if (!bIgnoreShield && Shield > 0.f)
	{
		const float Absorbed = FMath::Min(Shield, Remaining);
		Shield -= Absorbed;
		Remaining -= Absorbed;
	}
	const float Dealt = FMath::Min(Health, Remaining) + (Amount - Remaining);
	Health = FMath::Max(0.f, Health - Remaining);
	if (Health <= 0.f)
	{
		bDead = true;
		OnDied.Broadcast(Instigator, GetOwner(), WeaponId, bHeadshot);
	}
	OnHealthChanged.Broadcast();
	return Dealt;
}

void UFNHealthComponent::Heal(float HealthAmount, float ShieldAmount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bDead)
	{
		return;
	}
	Health = FMath::Clamp(Health + HealthAmount, 0.f, MaxHealth);
	Shield = FMath::Clamp(Shield + ShieldAmount, 0.f, MaxShield);
	OnHealthChanged.Broadcast();
}

void UFNHealthComponent::ResetForMatch(bool bDamageEnabled)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Health = MaxHealth;
	Shield = 0.f;
	bDead = false;
	bCanTakeDamage = bDamageEnabled;
	OnHealthChanged.Broadcast();
}

void UFNHealthComponent::OnRep_Values()
{
	OnHealthChanged.Broadcast();
}
