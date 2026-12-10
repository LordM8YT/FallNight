// FallNight playtest: server-authoritative health and shield.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FNHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FFNOnDied, AController*, Killer, AActor*, Victim, FName, WeaponId, bool, bHeadshot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFNOnHealthChanged);

UCLASS(ClassGroup=(FallNight), meta=(BlueprintSpawnableComponent))
class FALLNIGHT_API UFNHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFNHealthComponent();

	UPROPERTY(ReplicatedUsing=OnRep_Values, BlueprintReadOnly, Category="Health") float Health = 100.f;
	UPROPERTY(ReplicatedUsing=OnRep_Values, BlueprintReadOnly, Category="Health") float Shield = 0.f;
	UPROPERTY(ReplicatedUsing=OnRep_Values, BlueprintReadOnly, Category="Health") bool bDead = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health") float MaxShield = 100.f;

	/** False in the warm-up lobby so nobody can be killed before the match. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Health") bool bCanTakeDamage = false;

	UPROPERTY(BlueprintAssignable) FFNOnDied OnDied;
	UPROPERTY(BlueprintAssignable) FFNOnHealthChanged OnHealthChanged;

	/** Server only. Shield absorbs first unless bIgnoreShield (the zone). Returns damage dealt. */
	float ApplyDamage(float Amount, AController* Instigator, FName WeaponId, bool bHeadshot, bool bIgnoreShield = false);
	/** Server only. */
	void Heal(float HealthAmount, float ShieldAmount);
	/** Server only: full health, no shield, alive. */
	void ResetForMatch(bool bDamageEnabled);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION() void OnRep_Values();
};
