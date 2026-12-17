// FallNight playtest: Battle Royale match flow (server only).
// Warm-up lobby -> countdown -> match (loot + zone) -> winner/results -> back to warm-up.
// Written for a listen server, but nothing here depends on it, so a dedicated server can use it later.

#pragma once

#include "CoreMinimal.h"
#include "FNPlaytestGameMode.h"
#include "FNTypes.h"
#include "FNBRGameMode.generated.h"

class AFNCharacter;
class AFNGameState;
class AFNPlayerState;
class AFNBRPlayerController;

UCLASS(Config=Game)
class FALLNIGHT_API AFNBRGameMode : public AFNPlaytestGameMode
{
	GENERATED_BODY()

public:
	AFNBRGameMode();

	/** Can be overridden with ?MinPlayers=N in the URL or the FNMinPlayers console command. */
	UPROPERTY(EditAnywhere, Config, Category="Match") int32 MinPlayersToStart = 2;
	UPROPERTY(EditAnywhere, Config, Category="Match") float CountdownSeconds = 20.f;
	/** Used instead when the lobby is full. */
	UPROPERTY(EditAnywhere, Config, Category="Match") float FullLobbyCountdownSeconds = 8.f;
	UPROPERTY(EditAnywhere, Config, Category="Match") float ResultsSeconds = 15.f;
	/** Gives everyone this weapon in the warm-up lobby (damage is off there). */
	UPROPERTY(EditAnywhere, Config, Category="Match") FName WarmupWeapon = TEXT("Rifle");
	/** Reload the map when going back to the lobby instead of resetting in place. */
	UPROPERTY(EditAnywhere, Config, Category="Match") bool bTravelBackToLobby = false;

	UPROPERTY(EditAnywhere, Config, Category="Loot") int32 FallbackLootPoints = 80;

	/** "Gjenoppstand" (Resurgence): dead players respawn after RespawnSeconds until zone phase RespawnCutoffPhase starts. */
	UPROPERTY(EditAnywhere, Config, Category="Respawn") bool bRespawnEnabled = true;
	UPROPERTY(EditAnywhere, Config, Category="Respawn") float RespawnSeconds = 20.f;
	/** Zone phase index (0-based) from which death is final. 3 = from the 4th circle. */
	UPROPERTY(EditAnywhere, Config, Category="Respawn") int32 RespawnCutoffPhase = 3;
	UPROPERTY(EditAnywhere, Config, Category="Respawn") FName RespawnWeapon = TEXT("Pistol");

	/** Sky drop: match spawns start this far above their spawn point and glide down (players pick where they land).
	 *  0 or bDeployFromSky=False = spawn on the ground as before. Off in -FNAutoTest so the scripted test stays deterministic. */
	UPROPERTY(EditAnywhere, Config, Category="Deploy") bool bDeployFromSky = true;
	UPROPERTY(EditAnywhere, Config, Category="Deploy") float DeployHeight = 20000.f;
	/** Respawns (Resurgence) drop in from a lower height so the wait is not doubled. */
	UPROPERTY(EditAnywhere, Config, Category="Deploy") float RespawnDeployHeight = 9000.f;

	/** Runs a scripted self-test with 2-3 PIE clients (also on with -FNAutoTest). Never on in shipping. */
	UPROPERTY(EditAnywhere, Category="Test") bool bAutoTest = false;

	/** Upper limit; the real start radius fits the spawn and loot points. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float MaxInitialZoneRadius = 45000.f;
	UPROPERTY(EditAnywhere, Config, Category="Zone") TArray<FFNZonePhase> ZonePhases;

	// The zone scales with the number of players at match start, so a match takes about 8-12 minutes
	// whether 4 or 20 play. Values between the two lobby sizes are interpolated. Tune in DefaultGame.ini.
	UPROPERTY(EditAnywhere, Config, Category="Zone") int32 ZoneSmallLobbyPlayers = 4;
	UPROPERTY(EditAnywhere, Config, Category="Zone") int32 ZoneFullLobbyPlayers = 20;
	/** Start radius (fraction of the full map circle) for a small lobby. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneSmallLobbyRadiusScale = 0.55f;
	/** Multiplier on all wait and shrink times for a small and a full lobby. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneSmallLobbyTimeScale = 0.8f;
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneFullLobbyTimeScale = 1.2f;
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneMinStartRadius = 4000.f;
	/** Margin (cm) outside the outermost spawn/loot point for the first circle, so the storm reaches the coast in the first shrink. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneStartMargin = 1000.f;
	/** Seconds after match start before the storm "forms" and the first safe zone is shown (genre standard: the whole island is safe until then). Not scaled. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneFormSeconds = 120.f;
	/** Storm form time for a small lobby (ZoneSmallLobbyPlayers or fewer); interpolated up to ZoneFormSeconds for a full lobby.
	 *  With 2-4 players two minutes of nothing felt long. <= 0 = always ZoneFormSeconds. */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float ZoneSmallLobbyFormSeconds = 75.f;
	/** Damage per second while the head is under the sea surface (Z = SeaLevel). */
	UPROPERTY(EditAnywhere, Config, Category="Zone") float WaterDamagePerSecond = 8.f;

	bool IsDamageEnabled() const;
	EFNMatchPhase GetPhase() const;

	/** Called by AFNCharacter on the server when it dies. */
	void NotifyCharacterKilled(AFNCharacter* Victim, AController* Killer, FName WeaponId, bool bHeadshot);
	/** Pick the next living player for a dead player to watch. */
	APawn* FindSpectateTarget(APawn* Current, bool bNext) const;

	// Host commands (see AFNBRPlayerController exec functions).
	void ForceStart();
	void ForceEnd();
	void SetMinPlayers(int32 NewMin);
	void SetRespawnEnabled(bool bEnabled);

	// Lobby (called from AFNBRPlayerController server RPCs).
	void SetPlayerReady(AFNPlayerState* PS, bool bReady);
	/** 1 = play again, 2 = return to lobby. Allowed on the end screen and when eliminated mid-match. */
	void SetPostMatchChoice(AFNPlayerState* PS, uint8 Choice);
	void SetPlayerSkin(AController* C, int32 SkinIndex);
	/** Everyone connected pressed PLAY. */
	bool AllPlayersReady() const;
	/** Everyone connected picked PLAY AGAIN or RETURN TO LOBBY on the end screen. */
	bool AllPlayersChose() const;
	/** Seconds the results screen stays up at least, even when everyone has chosen. */
	UPROPERTY(EditAnywhere, Config, Category="Match") float MinResultsSeconds = 4.f;

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;

protected:
	AFNGameState* GetFNGameState() const;
	void MatchTick();
	void SetPhase(EFNMatchPhase NewPhase, float Seconds);
	int32 CountPlayers() const;
	int32 MaxPlayersSafe() const;
	void StartMatch();
	void EndMatch(AFNPlayerState* Winner);
	void ResetToLobby();
	void CheckWinCondition();
	void UpdateAliveCount();
	void RespawnForPhase(AController* Controller, const FTransform* At, bool bInMatch);

	void ClearWorldForNewRound();
	void RespawnInMatch(TWeakObjectPtr<AController> Controller);
	/** A player waiting to respawn whose respawn will not happen (cutoff reached, or refused): out for good, with a placement. */
	void EliminateWaitingPlayer(AFNPlayerState* PS);
	/** Every player still waiting for a respawn once the respawn window has closed. */
	void EliminateAllWaitingPlayers();
	float ZoneFormSecondsThisMatch = 120.f;
	bool PickRespawnTransform(FTransform& Out) const;
	void SpawnLoot(int32 Seed);
	/** Chance that a generated town house gets a loot chest each match. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Loot") float ChestChancePerHouse = 0.4f;
	void StartZone();
	void SetupZonePhase(int32 Index, const FVector& FromCenter, float FromRadius);
	void TickZone();

	void GatherSpawnTransforms(int32 Count, FRandomStream& Stream, TArray<FTransform>& Out) const;

	void AutoTestStep();
	void AutoTestCommand(int32 PlayerIndex, const FString& Command);
	void AutoTestFireBurst(int32 PlayerIndex);
	APlayerController* AutoTestPlayer(int32 Index) const;
	int32 AutoTestTick = -1;
	/** -FNRadioTest: scripted test of The Last Transmission instead of the combat script (needs host + 2 clients). */
	bool bRadioTest = false;
	void RadioTestStep(int32 T);

	FTimerHandle MatchTimer;
	FRandomStream ZoneStream;
	float InitialZoneRadius = 0.f;
	int32 NextTeamId = 1;
	int32 ParticipantsAtStart = 0;
	float ZoneTimeScale = 1.f;
	/** FNStart was used, so the countdown must not bounce back to the lobby on MinPlayersToStart. */
	bool bForceStarted = false;
};
