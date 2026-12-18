// FallNight playtest: Battle Royale controller. Spectating, hit markers, host commands, feedback link.

#pragma once

#include "CoreMinimal.h"
#include "FNPlaytestPlayerController.h"
#include "FNBRPlayerController.generated.h"

struct FFNDamageNumber
{
	float Value = 0.f;
	bool bHeadshot = false;
	float Time = 0.f;
};

class UFNMainMenuWidget;
class UFNPauseMenuWidget;
class UFNLobbyWidget;
class UFNRadioWidget;
class AFNRadioTransmitter;
class UAudioComponent;
class ACameraActor;

UCLASS()
class FALLNIGHT_API AFNBRPlayerController : public AFNPlaytestPlayerController
{
	GENERATED_BODY()

public:
	AFNBRPlayerController();

	static constexpr const TCHAR* DiscordUrl = TEXT("https://discord.gg/FFrk7wfbHq");

	/** Server: who this (dead or late) player watches. */
	void SetSpectateTarget(APawn* Target);
	APawn* GetSpectateTarget() const { return SpectateTarget; }

	UFUNCTION(Client, Unreliable)
	void ClientHitConfirm(bool bHeadshot, bool bKilled, float Damage);

	// Hit marker state for the HUD (local).
	float LastHitTime = -100.f;
	bool bLastHitHead = false;
	bool bLastHitKill = false;
	float LastDeathTime = -100.f;
	/** Where the last damage you took came from (for the HUD indicator). */
	FVector LastDamageFrom = FVector::ZeroVector;
	float LastDamageTime = -100.f;
	TArray<FFNDamageNumber> DamageNumbers;

	UFUNCTION(Client, Unreliable)
	void ClientTookDamage(FVector_NetQuantize From, float Damage);

	/** Host only: start the countdown now (5 s). */
	UFUNCTION(Exec) void FNStart();
	/** Host only: end the running match. */
	UFUNCTION(Exec) void FNEnd();
	/** Test: set this player's lobby ready flag (same as the PLAY/READY button). */
	UFUNCTION(Exec) void FNReady(int32 bOn);
	/** Test: post-match choice, 1 = play again, 2 = return to lobby (same as the end-screen buttons). */
	UFUNCTION(Exec) void FNPostMatch(int32 Choice);
	/** Test: run the main menu's quick play (find a match, else host one). */
	UFUNCTION(Exec) void FNQuickPlay();
	/** Host only: players needed before the countdown starts. */
	UFUNCTION(Exec) void FNMinPlayers(int32 Count);
	/** Host only: 1 = Gjenoppstand (respawn), 0 = classic BR. */
	UFUNCTION(Exec) void FNRespawn(int32 bOn);

	/** Test: aim at the nearest other player and fire once. */
	UFUNCTION(Exec) void FNDebugFire();
	/** Test: pick up the nearest pickup (teleports there on the server). */
	UFUNCTION(Exec) void FNDebugPickup();
	/** Test: write the match, player and inventory state to the log. */
	UFUNCTION(Exec) void FNDebugDump();
	/** Host test: make the zone start shrinking now and finish in 5 s. */
	UFUNCTION(Exec) void FNDebugZoneNow();
	/** Test: give a weapon by id (Pistol, SMG, Rifle, Shotgun, Sniper) and make it active. */
	UFUNCTION(Exec) void FNDebugGive(FName WeaponId);
	/** Big map (M) is open; read by the HUD. */
	bool bBigMapOpen = false;
	/** Toggle the big map (same as M). */
	UFUNCTION(Exec) void FNMap();
	/** Test: aim (0/1) and crouch (0/1), like holding the keys. */
	UFUNCTION(Exec) void FNDebugPose(int32 bAim, int32 bCrouch);
	/** Test camera: watch the nearest other player from a fixed angle around them (degrees from their facing), distance and height. Dist 0 = back to own view. */
	UFUNCTION(Exec) void FNDebugWatch(float AngleDeg, float Dist, float Height);
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> WatchCamera;
	/** Test: right-hand grip for a weapon (location x y z, rotation pitch yaw roll in hand_r space). Local only. */
	UFUNCTION(Exec) void FNGrip(FName WeaponId, float X, float Y, float Z, float Pitch, float Yaw, float Roll);
	/** Test: left wrist target for a weapon, in weapon space. Local only. */
	UFUNCTION(Exec) void FNLeftGrip(FName WeaponId, float X, float Y, float Z);
	/** Test: hip tilt of the long guns about the grip (pitch yaw roll, weapon space). */
	UFUNCTION(Exec) void FNHipTilt(float Pitch, float Yaw, float Roll);
	/** Test: force the player skin (0 military, 1 mercenary, 2 ghillie, 3 redneck). */
	UFUNCTION(Exec) void FNDebugSkin(int32 Index);
	/** Test: stand in front of the Nth nearest closed loot chest (0 = nearest), facing it. */
	UFUNCTION(Exec) void FNDebugGoChest(int32 Nth = 0);
	/** Test: press E (interact). */
	UFUNCTION(Exec) void FNDebugInteract();
	/** Test: log the hand bones in weapon space. */
	UFUNCTION(Exec) void FNHandDump();
	/** Test: fly a camera over the whole island and into every building, taking a screenshot and timing CPU/GPU at each stop.
	 *  Results: Saved/FlyTour/tour.csv and the screenshots. Also starts with -FNFlyTour on the command line (-FNFlyTourQuit quits after). */
	UFUNCTION(Exec) void FNFlyTour(int32 FramesPerStop = 45);
	struct FFlyStop { FVector Loc; FRotator Rot; FString Label; };
	TArray<FFlyStop> FlyStops;
	int32 FlyIndex = INDEX_NONE;
	int32 FlyFrame = 0;
	int32 FlyFramesPerStop = 45;
	TArray<float> FlyFrameMs, FlyGameMs, FlyRenderMs, FlyGpuMs;
	float FlyFirstFrameMs = 0.f;
	FString FlyCsv;
	FString FlyDir;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> FlyCamera;
	void TickFlyTour(float DeltaTime);
	void BuildFlyStops();
	/** Test: keep walking (forward/right -1..1, sprint 0/1) until called with 0 0 0. */
	UFUNCTION(Exec) void FNDebugMove(float Forward, float Right, int32 bSprint);
	/** Test: fire one shot straight ahead / press reload. */
	UFUNCTION(Exec) void FNDebugShoot();
	UFUNCTION(Exec) void FNDebugReload();
	/** Test: put the pawn on the ground at X Y (cm), facing Yaw. */
	UFUNCTION(Exec) void FNDebugTeleport(float X, float Y, float Yaw);
	FVector2D DebugMoveInput = FVector2D::ZeroVector;
	/** Test: teleport the pawn to the foot of each interior flight of the generated buildings and walk it up; result in Saved/StairTest.txt. */
	UFUNCTION(Exec) void FNStairTest(int32 YSign = 1, int32 OnePerVariant = 1, int32 StartIndex = 0);
	struct FStairRun { FString Label; FVector Start, End; float TargetZ = 0.f; float MaxZ = 0.f; };
	TArray<FStairRun> StairRuns;
	int32 StairIndex = INDEX_NONE;
	float StairTime = 0.f;
	FString StairLog;
	void TickStairTest(float DeltaTime);

	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Menus (local only).
	bool IsInMainMenu() const { return MainMenu != nullptr; }
	bool IsPauseMenuOpen() const { return PauseMenu != nullptr; }
	void SetPauseMenuOpen(bool bOpen);
	/** Main menu: start a listen server on Sildholmen (direct IP). */
	void HostDirectMatch();
	/** Leave the match (or stop hosting) and go back to the main menu. */
	void LeaveMatch();

	// ---- Lobby (Fortnite-style screen in the warm-up phase) and end-screen choices.
	UFUNCTION(Server, Reliable) void ServerSetReady(bool bReady);
	/** 1 = play again, 2 = return to lobby. */
	UFUNCTION(Server, Reliable) void ServerSetPostMatchChoice(uint8 Choice);
	UFUNCTION(Server, Reliable) void ServerSetSkin(int32 Index);
	bool IsLobbyOpen() const { return LobbyWidget != nullptr; }
	/** Close the lobby screen and run around in the warm-up area (Esc menu brings the screen back). */
	void LobbyWarmUp();
	/** Back to the lobby screen from the warm-up. */
	void OpenLobbyScreen();
	/** Next / previous skin (saved in the settings, sent to the server). */
	void LobbyCycleSkin(int32 Dir);
	/** Steam overlay invite. False (with a reason) when Steam or the session is not there. */
	bool LobbyInviteFriends(FString& OutReason);
	/** Is this the machine that hosts the match (can force the start)? */
	bool IsMatchHost() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Radio (The Last Transmission). The panel is local; every rule is checked on the server (FNRadio). ----
	void OpenRadioPanel(AFNRadioTransmitter* Transmitter);
	void CloseRadioPanel();
	bool IsRadioPanelOpen() const { return RadioWidget != nullptr; }
	AFNRadioTransmitter* GetRadioTransmitter() const { return RadioTransmitter.Get(); }
	/** Asks the server to transmit. Only ids go up; the server never trusts the client's view of cooldowns. */
	void RequestRadioTransmit(int32 MessageId, int32 PlaceId);
	UFUNCTION(Server, Reliable) void ServerRadioTransmit(AFNRadioTransmitter* Transmitter, uint8 MessageId, uint8 PlaceId);
	/** Server -> sender: result of the request (EFNRadioResult) and, for a cooldown, when to try again (server time). */
	UFUNCTION(Client, Reliable) void ClientRadioResult(uint8 Result, float RetryServerTime);
	/** Last answer from the server, for the panel. 255 = none yet. */
	uint8 LastRadioResult = 255;
	float LastRadioResultTime = -100.f;
	float LastRadioRetryServerTime = 0.f;
	/** Test: transmit message/place through transmitter Anchor (teleports in front of it first when bTeleport = 1). Ids are sent unchecked, to test the server. */
	UFUNCTION(Exec) void FNRadioSend(int32 Anchor, int32 MessageId, int32 PlaceId, int32 bTeleport = 1);
	/** Test: stand in front of transmitter N (anchor index), facing it. */
	UFUNCTION(Exec) void FNDebugGoRadio(int32 Index = 0);
	/** Test: write the radio log and the transmitters' state to the log. */
	UFUNCTION(Exec) void FNRadioDump();
	/** Test (host, one player): start a match, visit every transmitter, open the panel, transmit, open the map,
	 *  and save screenshots with the UI to Saved/RadioShots. Run with -FNAutoTest -ExecCmds="FNRadioShots". */
	UFUNCTION(Exec) void FNRadioShots();
	int32 RadioShotStep = -1;
	FTimerHandle RadioShotTimer;
	void RadioShotTick();
	void RadioShot(const FString& Name);
	/** Review screenshots (Saved/AuditShots). 0 = main menu pages (standalone, no -FNAutoTest), 1 = lobby, match HUD,
	 *  pause menu, big map and end screen (listen + -FNAutoTest). */
	UFUNCTION(Exec) void FNAuditShots(int32 Tour = 0);
	int32 AuditTour = 0;
	int32 AuditStep = 0;
	FTimerHandle AuditTimer;
	void AuditTick();
	/** Review screenshots of the map (Saved/MapShots): every POI from three sides at eye height and from above. */
	UFUNCTION(Exec) void FNMapShots();
	/** Test: free camera inside the Nth generated house, looking at the stairs (screenshot with FNShot). */
	UFUNCTION(Exec) void FNHouseCam(int32 Nth = 0, int32 Floor = 0);
	UFUNCTION(Exec) void FNShot(const FString& Name);
	/** Test: start a match (sky drop on) and screenshot the drop every 2 s into Saved/MapShots/drop_N. */
	UFUNCTION(Exec) void FNDropShots();
	FTimerHandle DropTimer;
	int32 DropStep = 0;
	TArray<FFlyStop> MapStops;
	int32 MapStep = 0;
	FTimerHandle MapTimer;
	void MapShotTick();
	/** Test: try a lighting look at runtime (sky light intensity, fog density, sun intensity, exposure bias, 1 = Lumen GI via the post process volume). Values < 0 keep the map's. */
	UFUNCTION(Exec) void FNLook(float Sky, float Fog, float Sun, float ExposureBias, int32 bLumen, float SunPitch = 0.f, float SunKelvin = 0.f);
	UFUNCTION(Server, Reliable) void ServerDebugGoRadio(int32 Index);

protected:
	UPROPERTY() TObjectPtr<UFNRadioWidget> RadioWidget;
	TWeakObjectPtr<AFNRadioTransmitter> RadioTransmitter;
	float RadioOpenedTime = 0.f;
	void UpdateRadioPanel();
	UPROPERTY(Replicated) TObjectPtr<APawn> SpectateTarget;

	void OnSpectateNext();
	void OnSpectatePrevious();
	void OnOpenDiscord();

	UFUNCTION(Server, Reliable) void ServerSpectateCycle(bool bNext);
	UFUNCTION(Server, Reliable) void ServerDebugPickup();
	UFUNCTION(Server, Reliable) void ServerDebugGive(FName WeaponId);
public:
	/** Automated test: run a test command on the owning client ("dump", "fire"). */
	UFUNCTION(Client, Reliable) void ClientDebugCommand(const FString& Command);
	void DebugPickupOnServer();
protected:

	bool bHadPawn = false;

	bool ShouldShowMainMenu() const;
	void OpenMainMenu();
	void OnEscape();
	void OnToggleControlsHint();
	void OnToggleBigMap();
	void UpdateMenuCamera(float DeltaTime);
	void UpdateLoopVolumes();
	/** Storm hum while the local player is outside the safe zone (fades in and out). */
	void UpdateZoneAudio(float DeltaTime);
	// Sea loop gets louder near the water; gulls call near the coast. Both from cheap radial traces every half second.
	void UpdateCoast();
	void RestoreGameInput();

	UPROPERTY() TObjectPtr<UFNMainMenuWidget> MainMenu;
	UPROPERTY() TObjectPtr<UFNPauseMenuWidget> PauseMenu;
	UPROPERTY() TObjectPtr<UFNLobbyWidget> LobbyWidget;
	UPROPERTY() TObjectPtr<ACameraActor> LobbyCamera;
	/** The player chose WARM UP; reset when the lobby phase ends. */
	bool bLobbyWarmup = false;
	bool bSentSkinPreference = false;
	bool ShouldShowLobby() const;
	void SetLobbyOpen(bool bOpen);
	void UpdateLobbyCamera(float DeltaTime, bool bSnap);
	void ApplyLobbyInputMode();
	UPROPERTY() TObjectPtr<ACameraActor> MenuCamera;
	UPROPERTY() TObjectPtr<UAudioComponent> SeaLoop;
	UPROPERTY() TObjectPtr<UAudioComponent> WindLoop;
	UPROPERTY() TObjectPtr<UAudioComponent> MusicLoop;
	UPROPERTY() TObjectPtr<UAudioComponent> ZoneLoop;
	float ZoneLoopVolume = 0.f;
	float MenuOrbitDeg = 0.f;
	float NextVolumeUpdate = 0.f;
	float NextCoastCheck = 0.f;
	float CoastFactor = 0.6f;
	float NextGull = 10.f;
	FTimerHandle WalkTimer;
	float WalkUntil = 0.f;
};
