// FallNight playtest: replicated match and zone state.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "FNTypes.h"
#include "FNGameState.generated.h"

class AFNZoneVisual;

USTRUCT(BlueprintType)
struct FFNKillFeedEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString Killer;
	UPROPERTY(BlueprintReadOnly) FString Victim;
	UPROPERTY(BlueprintReadOnly) FName WeaponId;
	UPROPERTY(BlueprintReadOnly) bool bHeadshot = false;
	/** Local time when it arrived; used by the HUD to fade entries. */
	UPROPERTY(BlueprintReadOnly) float LocalTime = 0.f;
};

/** One radio transmission as received on this machine (The Last Transmission). Ids only; text is built locally. */
struct FFNRadioEntry
{
	uint8 MessageId = 0;
	uint8 PlaceId = 0;
	uint8 AnchorIndex = 0;
	/** Signal tracking: estimated origin (cm) and its uncertainty. */
	FVector TraceCenter = FVector::ZeroVector;
	float TraceRadius = 0.f;
	/** Local time when it arrived (HUD fades and the map shows the trace for a while). */
	float LocalTime = 0.f;
};

UCLASS()
class FALLNIGHT_API AFNGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AFNGameState();

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") EFNMatchPhase Phase = EFNMatchPhase::WaitingForPlayers;
	/** Server world time when the current phase ends (countdown / results). 0 = no timer. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") float PhaseEndServerTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 AliveCount = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 MinPlayersToStart = 2;
	/** Lobby capacity (0 until the game mode sets it), so the HUD does not have to hardcode 20. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 MaxPlayers = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 MatchNumber = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") FString WinnerName;
	/** Resurgence: dead players come back until this zone phase index starts. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") bool bRespawnEnabled = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Match") int32 RespawnCutoffPhase = 3;
	bool IsRespawnActive() const { return bRespawnEnabled && Phase == EFNMatchPhase::InProgress && ZonePhaseIndex < RespawnCutoffPhase; }

	// Zone. The current circle is interpolated locally from these values.
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") bool bZoneActive = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") int32 ZonePhaseIndex = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") int32 ZoneNumPhases = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") FVector ZoneStartCenter = FVector::ZeroVector;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneStartRadius = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") FVector ZoneEndCenter = FVector::ZeroVector;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneEndRadius = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneShrinkStartTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneShrinkEndTime = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneDamagePerSecond = 0.f;
	/** Server time when the next safe zone (white ring) is shown. Before it, the storm is "forming" and nothing is drawn. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Zone") float ZoneRevealTime = 0.f;
	bool IsNextZoneRevealed() const { return GetServerWorldTimeSeconds() >= ZoneRevealTime; }

	/** Local copy, filled by MulticastKillFeed. */
	UPROPERTY(BlueprintReadOnly, Category="Match") TArray<FFNKillFeedEntry> KillFeed;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastKillFeed(const FString& Killer, const FString& Victim, FName WeaponId, bool bHeadshot);

	/** Drops the feed on every machine when a new match starts (it is local, so a plain Reset only worked on the server). */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastClearKillFeed();

	// ---- Radio network (The Last Transmission, FNRadio.h) ----
	/** Local log of received transmissions, newest last. */
	TArray<FFNRadioEntry> RadioLog;
	/** Everyone gets the same ids in the same order on this one reliable channel. No sender is ever sent. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRadio(uint8 MessageId, uint8 PlaceId, uint8 AnchorIndex, FVector_NetQuantize TraceCenter, float TraceRadius);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastClearRadio();
	// Server only.
	float RadioLastServerTime = -1000.f;
	float RadioNextAutoTime = 0.f;
	FVector RadioGunfireLoc = FVector::ZeroVector;
	float RadioGunfireTime = -1000.f;
	int32 RadioSuppliesThisMatch = 0;

	UFUNCTION(BlueprintPure, Category="Zone") FVector GetZoneCenter() const;
	UFUNCTION(BlueprintPure, Category="Zone") float GetZoneRadius() const;
	UFUNCTION(BlueprintPure, Category="Zone") bool IsInsideZone(const FVector& Location) const;
	/** Seconds until the circle starts shrinking (0 while shrinking). */
	UFUNCTION(BlueprintPure, Category="Zone") float GetSecondsUntilShrink() const;
	UFUNCTION(BlueprintPure, Category="Zone") bool IsZoneShrinking() const;
	UFUNCTION(BlueprintPure, Category="Match") float GetPhaseSecondsLeft() const;

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY() TObjectPtr<AFNZoneVisual> ZoneVisual;
};
