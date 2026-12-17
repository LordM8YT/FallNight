// FallNight playtest: per-player match state. TeamId is there from day one so squads can come later.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "FNPlayerState.generated.h"

UCLASS()
class FALLNIGHT_API AFNPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	/** Solo: every player gets their own team. Squads: shared id. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 TeamId = INDEX_NONE;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 Kills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 DamageDealt = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") bool bAlive = false;
	/** 1 = winner. 0 while the match is running. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 Placement = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") FString KilledBy;
	/** Resurgence: server time when this player comes back (0 = not waiting). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") float RespawnAtServerTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 Deaths = 0;

	/** Lobby: pressed PLAY. The countdown starts when everyone is ready (or the host forces it). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Lobby") bool bReady = false;
	/** End screen choice: 0 none yet, 1 play again (ready in the next lobby), 2 return to lobby (not ready). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Lobby") uint8 PostMatchChoice = 0;
	/** Chosen skin index (sticky across rounds and respawns). -1 = not chosen yet. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Lobby") int32 PreferredSkin = -1;

	/** Radio (The Last Transmission): transmissions used this match and when this player may transmit again.
	 *  Server authoritative; replicated to the owner only, for the panel's countdown. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Radio") int32 RadioUses = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Radio") float RadioNextServerTime = 0.f;

	/** Server only. */
	void ResetForMatch(bool bInMatch);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;
};
