#include "FNPlayerState.h"

#include "Net/UnrealNetwork.h"

void AFNPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNPlayerState, TeamId);
	DOREPLIFETIME(AFNPlayerState, Kills);
	DOREPLIFETIME(AFNPlayerState, DamageDealt);
	DOREPLIFETIME(AFNPlayerState, bAlive);
	DOREPLIFETIME(AFNPlayerState, Placement);
	DOREPLIFETIME(AFNPlayerState, KilledBy);
	DOREPLIFETIME(AFNPlayerState, RespawnAtServerTime);
	DOREPLIFETIME(AFNPlayerState, Deaths);
	DOREPLIFETIME(AFNPlayerState, bReady);
	DOREPLIFETIME(AFNPlayerState, PostMatchChoice);
	DOREPLIFETIME(AFNPlayerState, PreferredSkin);
	DOREPLIFETIME_CONDITION(AFNPlayerState, RadioUses, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AFNPlayerState, RadioNextServerTime, COND_OwnerOnly);
}

void AFNPlayerState::ResetForMatch(bool bInMatch)
{
	Kills = 0;
	DamageDealt = 0;
	bAlive = bInMatch;
	Placement = 0;
	KilledBy.Reset();
	RespawnAtServerTime = 0.f;
	Deaths = 0;
	RadioUses = 0;
	RadioNextServerTime = 0.f;
	ForceNetUpdate();
}

void AFNPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AFNPlayerState* Other = Cast<AFNPlayerState>(PlayerState))
	{
		Other->TeamId = TeamId;
		Other->PreferredSkin = PreferredSkin;
	}
}
