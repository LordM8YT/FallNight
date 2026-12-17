#include "FNBRGameMode.h"

#include "FNBRPlayerController.h"
#include "FNCharacter.h"
#include "FNGameState.h"
#include "FNHUD.h"
#include "FNHealthComponent.h"
#include "FNLootPoint.h"
#include "FNPickup.h"
#include "FNLootChest.h"
#include "FNRadio.h"
#include "FNBuildings.h"
#include "Engine/StaticMeshActor.h"
#include "FNPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSubsystemNames.h"
#include "FNInventoryComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogFNMatch, Log, All);

AFNBRGameMode::AFNBRGameMode()
{
	GameStateClass = AFNGameState::StaticClass();
	PlayerStateClass = AFNPlayerState::StaticClass();
	PlayerControllerClass = AFNBRPlayerController::StaticClass();
	HUDClass = AFNHUD::StaticClass();

	DefaultPawnClass = AFNCharacter::StaticClass();

	// Zone: about 9 minutes from the first wait to the last circle.
	auto Phase = [](float Fraction, float Wait, float Shrink, float Dps)
	{
		FFNZonePhase P;
		P.RadiusFraction = Fraction;
		P.WaitSeconds = Wait;
		P.ShrinkSeconds = Shrink;
		P.DamagePerSecond = Dps;
		return P;
	};
	ZonePhases = {
		Phase(0.60f, 90.f, 60.f, 1.f),
		Phase(0.36f, 60.f, 45.f, 2.f),
		Phase(0.20f, 45.f, 40.f, 4.f),
		Phase(0.10f, 40.f, 30.f, 6.f),
		Phase(0.04f, 30.f, 25.f, 8.f),
		Phase(0.00f, 20.f, 20.f, 12.f),
	};
}

AFNGameState* AFNBRGameMode::GetFNGameState() const
{
	return GetGameState<AFNGameState>();
}

EFNMatchPhase AFNBRGameMode::GetPhase() const
{
	const AFNGameState* GS = GetFNGameState();
	return GS ? GS->Phase : EFNMatchPhase::WaitingForPlayers;
}

bool AFNBRGameMode::IsDamageEnabled() const
{
	return GetPhase() == EFNMatchPhase::InProgress;
}

void AFNBRGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// A Blueprint child can tune the soldier (mesh offsets, sockets, sounds) without code.
	static const TCHAR* SoldierBP = TEXT("/Game/FallNight/Playtest/BP_FN_PlaytestSoldier");
	if (FPackageName::DoesPackageExist(SoldierBP))
	{
		if (UClass* Loaded = LoadClass<APawn>(nullptr, TEXT("/Game/FallNight/Playtest/BP_FN_PlaytestSoldier.BP_FN_PlaytestSoldier_C")))
		{
			DefaultPawnClass = Loaded;
		}
	}
	MinPlayersToStart = FMath::Max(1, UGameplayStatics::GetIntOption(Options, TEXT("MinPlayers"), MinPlayersToStart));
}

void AFNBRGameMode::InitGameState()
{
	Super::InitGameState();
	if (AFNGameState* GS = GetFNGameState())
	{
		GS->MinPlayersToStart = MinPlayersToStart;
		GS->MaxPlayers = MaxPlayersSafe();
		GS->bRespawnEnabled = bRespawnEnabled;
		GS->RespawnCutoffPhase = RespawnCutoffPhase;
	}
}

void AFNBRGameMode::SetRespawnEnabled(bool bEnabled)
{
	bRespawnEnabled = bEnabled;
	if (AFNGameState* GS = GetFNGameState())
	{
		GS->bRespawnEnabled = bEnabled;
		GS->ForceNetUpdate();
	}
	UE_LOG(LogFNMatch, Display, TEXT("Respawn (Gjenoppstand) %s"), bEnabled ? TEXT("on") : TEXT("off"));
}

void AFNBRGameMode::StartPlay()
{
	Super::StartPlay();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("FNAutoTest")))
	{
		bAutoTest = true;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FNRadioTest")))
	{
		bAutoTest = true;
		bRadioTest = true;
	}
	if (bAutoTest)
	{
		RespawnSeconds = 3.f;
		CountdownSeconds = 3.f;
		FullLobbyCountdownSeconds = 3.f;
		ResultsSeconds = 6.f;
		bDeployFromSky = false;
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest: enabled"));
	}
#endif
	SetPhase(EFNMatchPhase::WaitingForPlayers, 0.f);
	// The Last Transmission: the coastal radio network stands on the island for the whole session.
	FNRadio::SpawnTransmitters(GetWorld());
	GetWorldTimerManager().SetTimer(MatchTimer, this, &AFNBRGameMode::MatchTick, 1.f, true);
}

void AFNBRGameMode::SetPhase(EFNMatchPhase NewPhase, float Seconds)
{
	AFNGameState* GS = GetFNGameState();
	if (!GS)
	{
		return;
	}
	GS->Phase = NewPhase;
	GS->PhaseEndServerTime = Seconds > 0.f ? GS->GetServerWorldTimeSeconds() + Seconds : 0.f;
	GS->ForceNetUpdate();
	UE_LOG(LogFNMatch, Display, TEXT("Match phase -> %s (%.0f s)"), *UEnum::GetValueAsString(NewPhase), Seconds);
}

int32 AFNBRGameMode::CountPlayers() const
{
	int32 Count = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->IsValid())
		{
			++Count;
		}
	}
	return Count;
}

void AFNBRGameMode::MatchTick()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS)
	{
		return;
	}
	const int32 Players = CountPlayers();
#if !UE_BUILD_SHIPPING
	if (bAutoTest)
	{
		AutoTestStep();
	}
#endif
	switch (GS->Phase)
	{
	case EFNMatchPhase::WaitingForPlayers:
		// Lobby: the countdown starts once everyone pressed PLAY (the host can force it with START NOW / FNStart).
		if (Players >= MinPlayersToStart && AllPlayersReady())
		{
			SetPhase(EFNMatchPhase::Countdown, Players >= MaxPlayersSafe() ? FullLobbyCountdownSeconds : CountdownSeconds);
		}
		break;
	case EFNMatchPhase::Countdown:
		// A host who pressed FNStart on purpose is not thrown back to the lobby for having too few players.
		if (!bForceStarted && (Players < MinPlayersToStart || !AllPlayersReady()))
		{
			SetPhase(EFNMatchPhase::WaitingForPlayers, 0.f);
		}
		else if (GS->GetPhaseSecondsLeft() <= 0.f)
		{
			StartMatch();
		}
		break;
	case EFNMatchPhase::InProgress:
		TickZone();
		FNRadio::TickNetwork(GetWorld());
		CheckWinCondition();
		break;
	case EFNMatchPhase::Ended:
		// Everyone chose PLAY AGAIN / RETURN TO LOBBY: no need to sit out the rest of the results timer.
		if (GS->GetPhaseSecondsLeft() <= 0.f || (AllPlayersChose() && GS->GetPhaseSecondsLeft() <= ResultsSeconds - MinResultsSeconds))
		{
			ResetToLobby();
		}
		break;
	}
}

int32 AFNBRGameMode::MaxPlayersSafe() const
{
	return GameSession ? FMath::Max(1, GameSession->MaxPlayers) : 20;
}

// ---------------------------------------------------------------- Players

void AFNBRGameMode::PostLogin(APlayerController* NewPlayer)
{
	if (AFNPlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<AFNPlayerState>() : nullptr)
	{
		// Without Steam the online subsystem names players after the PC ("Gaming-8862..."). Use "Player N" instead.
		IOnlineSubsystem* OSS = Online::GetSubsystem(GetWorld());
		if (!OSS || OSS->GetSubsystemName() != STEAM_SUBSYSTEM)
		{
			ChangeName(NewPlayer, FString::Printf(TEXT("Player %d"), NextTeamId), false);
		}
		PS->TeamId = NextTeamId++;
		PS->ResetForMatch(false);
		PS->bReady = false;
		PS->PostMatchChoice = 0;
	}
	Super::PostLogin(NewPlayer);

	// Joined during a match: watch someone until the next round.
	const EFNMatchPhase Phase = GetPhase();
	if (Phase == EFNMatchPhase::InProgress || Phase == EFNMatchPhase::Ended)
	{
		if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(NewPlayer))
		{
			PC->SetSpectateTarget(FindSpectateTarget(nullptr, true));
		}
	}
}

void AFNBRGameMode::Logout(AController* Exiting)
{
	APawn* LeavingPawn = Exiting ? Exiting->GetPawn() : nullptr;
	AFNPlayerState* PS = Exiting ? Exiting->GetPlayerState<AFNPlayerState>() : nullptr;
	if (PS && PS->bAlive && GetPhase() == EFNMatchPhase::InProgress)
	{
		PS->bAlive = false;
		if (AFNGameState* GS = GetFNGameState())
		{
			GS->MulticastKillFeed(FString(), PS->GetPlayerName(), TEXT("Left"), false);
		}
	}
	Super::Logout(Exiting);
	// Dead players watching the one who left would keep a dangling camera target until the next round.
	if (LeavingPawn)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(It->Get()))
			{
				if (PC->GetSpectateTarget() == LeavingPawn)
				{
					PC->SetSpectateTarget(FindSpectateTarget(LeavingPawn, true));
				}
			}
		}
	}
	GetWorldTimerManager().SetTimerForNextTick(this, &AFNBRGameMode::CheckWinCondition);
}

bool AFNBRGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	const EFNMatchPhase Phase = GetPhase();
	if (Phase == EFNMatchPhase::InProgress || Phase == EFNMatchPhase::Ended)
	{
		return false;
	}
	return Super::PlayerCanRestart_Implementation(Player);
}

AActor* AFNBRGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Random start in the lobby so players don't stack.
	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}
	if (Starts.Num() > 0)
	{
		return Starts[FMath::RandRange(0, Starts.Num() - 1)];
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

APawn* AFNBRGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// Some player starts are tilted; players always spawn upright.
	FTransform Upright = SpawnTransform;
	Upright.SetRotation(FRotator(0.f, SpawnTransform.Rotator().Yaw, 0.f).Quaternion());
	return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Upright);
}

void AFNBRGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, FRotator(0.f, StartRotation.Yaw, 0.f));
}

void AFNBRGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	// Lobby loadout so people can try the guns; damage is off until the match starts.
	const EFNMatchPhase Phase = GetPhase();
	if (Phase == EFNMatchPhase::WaitingForPlayers || Phase == EFNMatchPhase::Countdown)
	{
		if (AFNCharacter* Char = Cast<AFNCharacter>(NewPlayer ? NewPlayer->GetPawn() : nullptr))
		{
			Char->ResetForMatch(false);
			if (!WarmupWeapon.IsNone())
			{
				Char->GiveWeapon(WarmupWeapon, 120);
			}
		}
	}
}

void AFNBRGameMode::RespawnForPhase(AController* Controller, const FTransform* At, bool bInMatch)
{
	if (!Controller)
	{
		return;
	}
	if (APawn* Old = Controller->GetPawn())
	{
		Controller->UnPossess();
		Old->Destroy();
	}
	if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(Controller))
	{
		PC->SetSpectateTarget(nullptr);
	}
	if (At)
	{
		RestartPlayerAtTransform(Controller, *At);
	}
	else
	{
		RestartPlayer(Controller);
	}
	if (AFNPlayerState* PS = Controller->GetPlayerState<AFNPlayerState>())
	{
		PS->ResetForMatch(bInMatch);
	}
	if (bInMatch)
	{
		if (AFNCharacter* Char = Cast<AFNCharacter>(Controller->GetPawn()))
		{
			Char->ResetForMatch(true);
		}
	}
}

// ---------------------------------------------------------------- Match flow

void AFNBRGameMode::StartMatch()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS)
	{
		return;
	}
	bForceStarted = false;
	SetPhase(EFNMatchPhase::InProgress, 0.f);
	for (APlayerState* P : GS->PlayerArray)
	{
		if (AFNPlayerState* PS = Cast<AFNPlayerState>(P))
		{
			PS->bReady = false;
			PS->PostMatchChoice = 0;
		}
	}
	GS->MatchNumber++;
	GS->WinnerName.Reset();
	GS->KillFeed.Reset();
	GS->MulticastClearKillFeed();
	ClearWorldForNewRound();

	TArray<AController*> Controllers;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			Controllers.Add(PC);
		}
	}
	FRandomStream Stream(FMath::Rand());
	TArray<FTransform> Spawns;
	GatherSpawnTransforms(Controllers.Num(), Stream, Spawns);
	const bool bDrop = bDeployFromSky && DeployHeight > 0.f;
	for (int32 i = 0; i < Controllers.Num(); ++i)
	{
		if (bDrop && Spawns.IsValidIndex(i))
		{
			// Sky drop: everyone starts high above a spread-out spawn and glides to wherever they want to land.
			Spawns[i].AddToTranslation(FVector(0.f, 0.f, DeployHeight));
		}
		RespawnForPhase(Controllers[i], Spawns.IsValidIndex(i) ? &Spawns[i] : nullptr, true);
		if (AFNCharacter* Char = bDrop && Spawns.IsValidIndex(i) ? Cast<AFNCharacter>(Controllers[i]->GetPawn()) : nullptr)
		{
			Char->StartDeploy();
		}
	}
	ParticipantsAtStart = Controllers.Num();

	SpawnLoot(FMath::Rand());
	FNRadio::ResetForMatch(GetWorld());
	StartZone();
	UpdateAliveCount();
	UE_LOG(LogFNMatch, Display, TEXT("Match %d started with %d players."), GS->MatchNumber, ParticipantsAtStart);
}

void AFNBRGameMode::EndMatch(AFNPlayerState* Winner)
{
	AFNGameState* GS = GetFNGameState();
	if (!GS || GS->Phase != EFNMatchPhase::InProgress)
	{
		return;
	}
	if (Winner)
	{
		Winner->Placement = 1;
		Winner->ForceNetUpdate();
		GS->WinnerName = Winner->GetPlayerName();
	}
	GS->bZoneActive = false;
	SetPhase(EFNMatchPhase::Ended, ResultsSeconds);
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		It->Health->bCanTakeDamage = false;
	}
	UE_LOG(LogFNMatch, Display, TEXT("Match ended. Winner: %s"), Winner ? *Winner->GetPlayerName() : TEXT("none"));
}

void AFNBRGameMode::ResetToLobby()
{
	if (bTravelBackToLobby)
	{
		GetWorld()->ServerTravel(TEXT("?restart"), false);
		return;
	}
	ClearWorldForNewRound();
	if (AFNGameState* GS = GetFNGameState())
	{
		GS->bZoneActive = false;
		// PLAY AGAIN on the end screen = already ready in the new lobby; everyone else has to press PLAY.
		for (APlayerState* P : GS->PlayerArray)
		{
			if (AFNPlayerState* PS = Cast<AFNPlayerState>(P))
			{
				PS->bReady = PS->PostMatchChoice == 1;
				PS->PostMatchChoice = 0;
				PS->ForceNetUpdate();
			}
		}
	}
	SetPhase(EFNMatchPhase::WaitingForPlayers, 0.f);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		RespawnForPhase(It->Get(), nullptr, false);
	}
	UpdateAliveCount();
}

void AFNBRGameMode::UpdateAliveCount()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS)
	{
		return;
	}
	int32 Alive = 0;
	for (APlayerState* PS : GS->PlayerArray)
	{
		const AFNPlayerState* FNPS = Cast<AFNPlayerState>(PS);
		if (FNPS && FNPS->bAlive)
		{
			++Alive;
		}
	}
	GS->AliveCount = Alive;
}

void AFNBRGameMode::CheckWinCondition()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS || GS->Phase != EFNMatchPhase::InProgress)
	{
		return;
	}
	UpdateAliveCount();
	TSet<int32> Teams;
	AFNPlayerState* Last = nullptr;
	for (APlayerState* PS : GS->PlayerArray)
	{
		AFNPlayerState* FNPS = Cast<AFNPlayerState>(PS);
		if (FNPS && FNPS->bAlive && IsValid(FNPS->GetOwner()))
		{
			Teams.Add(FNPS->TeamId);
			Last = FNPS;
		}
	}
	// Solo test (one player) keeps going until that player dies.
	if (Teams.Num() == 0 || (Teams.Num() == 1 && ParticipantsAtStart > 1))
	{
		EndMatch(Teams.Num() == 1 ? Last : nullptr);
	}
}

void AFNBRGameMode::NotifyCharacterKilled(AFNCharacter* Victim, AController* Killer, FName WeaponId, bool bHeadshot)
{
	AFNGameState* GS = GetFNGameState();
	if (!Victim || !GS)
	{
		return;
	}
	AController* VictimController = Victim->GetController();
	AFNPlayerState* VictimPS = Victim->GetPlayerState<AFNPlayerState>();
	AFNPlayerState* KillerPS = Killer ? Killer->GetPlayerState<AFNPlayerState>() : nullptr;

	const bool bWillRespawn = GS->IsRespawnActive() && VictimPS && VictimController;
	if (bWillRespawn)
	{
		// Resurgence: not out yet. Come back in RespawnSeconds somewhere inside the zone.
		VictimPS->Deaths++;
		VictimPS->RespawnAtServerTime = GS->GetServerWorldTimeSeconds() + RespawnSeconds;
		VictimPS->KilledBy = KillerPS && KillerPS != VictimPS ? KillerPS->GetPlayerName() : (WeaponId == TEXT("Zone") ? TEXT("Sonen") : (WeaponId == TEXT("Water") ? TEXT("Havet") : FString()));
		VictimPS->ForceNetUpdate();
		FTimerHandle Handle;
		TWeakObjectPtr<AController> Weak(VictimController);
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Weak]() { RespawnInMatch(Weak); }), RespawnSeconds, false);
	}
	else if (GS->Phase == EFNMatchPhase::InProgress && VictimPS)
	{
		UpdateAliveCount();
		VictimPS->Placement = FMath::Max(1, GS->AliveCount);
		VictimPS->bAlive = false;
		VictimPS->KilledBy = KillerPS && KillerPS != VictimPS ? KillerPS->GetPlayerName() : (WeaponId == TEXT("Zone") ? TEXT("Sonen") : (WeaponId == TEXT("Water") ? TEXT("Havet") : FString()));
		VictimPS->ForceNetUpdate();
	}
	if (KillerPS && KillerPS != VictimPS)
	{
		KillerPS->Kills++;
		KillerPS->ForceNetUpdate();
	}
	GS->MulticastKillFeed(KillerPS && KillerPS != VictimPS ? KillerPS->GetPlayerName() : FString(),
		VictimPS ? VictimPS->GetPlayerName() : Victim->GetName(), WeaponId, bHeadshot);

	// The dead player watches the killer; everyone who watched the victim follows the killer too.
	APawn* KillerPawn = Killer ? Killer->GetPawn() : nullptr;
	if (KillerPawn == Victim || (KillerPawn && Cast<AFNCharacter>(KillerPawn) && Cast<AFNCharacter>(KillerPawn)->IsDead()))
	{
		KillerPawn = nullptr;
	}
	if (VictimController)
	{
		VictimController->UnPossess();
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(It->Get());
		if (PC && (PC == VictimController || PC->GetSpectateTarget() == Victim))
		{
			PC->SetSpectateTarget(KillerPawn ? KillerPawn : FindSpectateTarget(Victim, true));
		}
	}

	if (GS->Phase == EFNMatchPhase::InProgress)
	{
		CheckWinCondition();
	}
	else if (VictimController && GS->Phase != EFNMatchPhase::Ended)
	{
		// Should not happen (no damage in the lobby), but never leave anyone without a body there.
		FTimerHandle Handle;
		TWeakObjectPtr<AController> Weak(VictimController);
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Weak]()
		{
			if (Weak.IsValid() && !Weak->GetPawn())
			{
				RespawnForPhase(Weak.Get(), nullptr, false);
			}
		}), 3.f, false);
	}
}

APawn* AFNBRGameMode::FindSpectateTarget(APawn* Current, bool bNext) const
{
	TArray<APawn*> Alive;
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetController())
		{
			Alive.Add(*It);
		}
	}
	if (Alive.Num() == 0)
	{
		return nullptr;
	}
	const int32 Index = Alive.IndexOfByKey(Current);
	if (Index == INDEX_NONE)
	{
		return Alive[0];
	}
	return Alive[(Index + (bNext ? 1 : Alive.Num() - 1)) % Alive.Num()];
}

void AFNBRGameMode::ForceStart()
{
	const EFNMatchPhase Phase = GetPhase();
	if (Phase == EFNMatchPhase::WaitingForPlayers || Phase == EFNMatchPhase::Countdown)
	{
		bForceStarted = true;
		SetPhase(EFNMatchPhase::Countdown, 5.f);
	}
}

void AFNBRGameMode::ForceEnd()
{
	if (GetPhase() == EFNMatchPhase::InProgress)
	{
		EndMatch(nullptr);
	}
}

void AFNBRGameMode::SetMinPlayers(int32 NewMin)
{
	MinPlayersToStart = FMath::Clamp(NewMin, 1, 100);
	if (AFNGameState* GS = GetFNGameState())
	{
		GS->MinPlayersToStart = MinPlayersToStart;
	}
}

// ---------------------------------------------------------------- Spawns and loot

void AFNBRGameMode::GatherSpawnTransforms(int32 Count, FRandomStream& Stream, TArray<FTransform>& Out) const
{
	TArray<FTransform> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(It->GetActorTransform());
	}
	if (Starts.Num() == 0)
	{
		return;
	}
	for (int32 i = Starts.Num() - 1; i > 0; --i)
	{
		Starts.Swap(i, Stream.RandRange(0, i));
	}
	for (int32 i = 0; i < Count; ++i)
	{
		FTransform T = Starts[i % Starts.Num()];
		T.SetRotation(FRotator(0.f, T.Rotator().Yaw, 0.f).Quaternion());
		if (i >= Starts.Num())
		{
			// More players than starts: spread around a start.
			const FVector Offset = FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f).Vector() * Stream.FRandRange(300.f, 800.f);
			T.AddToTranslation(Offset + FVector(0, 0, 50.f));
		}
		Out.Add(T);
	}
}

void AFNBRGameMode::ClearWorldForNewRound()
{
	// Collected first: Destroy() can spawn or remove actors (drop inventory, ragdoll cleanup), which
	// would invalidate the actor iterator underneath us.
	TArray<AActor*> Doomed;
	for (TActorIterator<AFNPickup> It(GetWorld()); It; ++It)
	{
		Doomed.Add(*It);
	}
	for (TActorIterator<AFNLootChest> It(GetWorld()); It; ++It)
	{
		Doomed.Add(*It);
	}
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->GetController() || It->IsDead())
		{
			Doomed.Add(*It);
		}
	}
	for (AActor* A : Doomed)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
}

void AFNBRGameMode::SpawnLoot(int32 Seed)
{
	struct FPoint
	{
		FVector Location;
		int32 Tier;
		float Chance;
	};
	TArray<FPoint> Points;
	for (TActorIterator<AFNLootPoint> It(GetWorld()); It; ++It)
	{
		Points.Add({ It->GetActorLocation(), It->Tier, It->SpawnChance });
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			const FString TagString = Tag.ToString();
			if (TagString.StartsWith(TEXT("LootSpawn")))
			{
				Points.Add({ It->GetActorLocation(), TagString.Contains(TEXT("High")) ? 1 : 0, 0.85f });
				break;
			}
		}
	}

	FRandomStream Stream(Seed);

	// Generated town houses: floor loot on every storey and a chance of a chest per house, as in other battle royales
	// (the hand-placed points mostly sat in the POIs and on the ground floor).
	int32 Chests = 0;
	const int32 HandPlaced = Points.Num();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const FFNBuildingVariant* V = FNBuildings::Find(*It);
		if (!V)
		{
			continue;
		}
		const float X0 = -V->W / 2.f, X1 = V->W / 2.f, Y0 = -V->D / 2.f, Y1 = V->D / 2.f;
		// Free spots away from the stairs (they run along X0 from Y0 + 1.5) and the doors.
		const FVector2D Spots[] = { { X1 - 1.2f, Y0 + 1.2f }, { X1 - 1.4f, 0.f }, { X0 + 4.5f, Y1 - 1.2f }, { 0.25f * X1, 0.3f * Y1 } };
		for (int32 K = 0; K < V->Floors; ++K)
		{
			if (Stream.FRand() < 0.6f)
			{
				const FVector2D P = Spots[Stream.RandRange(0, UE_ARRAY_COUNT(Spots) - 1)];
				Points.Add({ FNBuildings::ToWorld(*It, P.X, P.Y, K * V->FH + 0.3f), 0, 1.f });
			}
		}
		if (Stream.FRand() < ChestChancePerHouse)
		{
			// Against the inner face of the Y1 wall, lid hinge to the wall, on a random storey.
			const int32 K = Stream.RandRange(0, V->Floors - 1);
			const FVector Loc = FNBuildings::ToWorld(*It, X1 - 1.7f, Y1 - 0.85f, K * V->FH + 0.01f);   // back edge 0.3 m off the wall so the lid clears it
			const FRotator Rot(0.f, It->GetActorRotation().Yaw + 180.f, 0.f);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AFNLootChest* Chest = GetWorld()->SpawnActor<AFNLootChest>(AFNLootChest::StaticClass(), Loc, Rot, SP))
			{
				Chest->Seed = Stream.RandHelper(INT32_MAX);
				++Chests;
			}
		}
	}
	UE_LOG(LogFNMatch, Display, TEXT("Loot: %d hand-placed points, %d in houses, %d chests."), HandPlaced, Points.Num() - HandPlaced, Chests);

	if (Points.Num() == 0)
	{
		// No loot points on this map: scatter loot around the player starts.
		TArray<FVector> Starts;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Starts.Add(It->GetActorLocation());
		}
		for (int32 i = 0; i < FallbackLootPoints && Starts.Num() > 0; ++i)
		{
			const FVector Base = Starts[Stream.RandRange(0, Starts.Num() - 1)];
			const FVector Offset = FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f).Vector() * Stream.FRandRange(200.f, 2500.f);
			Points.Add({ Base + Offset, 0, 1.f });
		}
		UE_LOG(LogFNMatch, Warning, TEXT("No AFNLootPoint or LootSpawn actors found; using %d scattered points."), Points.Num());
	}

	auto RollWeapon = [&Stream](int32 Tier) -> FName
	{
		// Weights: Pistol, SMG, Rifle, Shotgun, Sniper.
		static const FName Ids[] = { TEXT("Pistol"), TEXT("SMG"), TEXT("Rifle"), TEXT("Shotgun"), TEXT("Sniper") };
		const float Normal[] = { 28.f, 26.f, 20.f, 18.f, 8.f };
		const float High[] = { 8.f, 18.f, 34.f, 18.f, 22.f };
		const float* W = Tier > 0 ? High : Normal;
		float Total = 0.f;
		for (int32 i = 0; i < 5; ++i) { Total += W[i]; }
		float R = Stream.FRandRange(0.f, Total);
		for (int32 i = 0; i < 5; ++i)
		{
			if (R < W[i]) { return Ids[i]; }
			R -= W[i];
		}
		return Ids[0];
	};

	int32 Spawned = 0;
	for (const FPoint& P : Points)
	{
		if (Stream.FRand() > P.Chance)
		{
			continue;
		}
		const float Roll = Stream.FRand();
		FFNPickupData D;
		if (Roll < 0.42f)
		{
			D.Type = EFNItemType::Weapon;
			D.WeaponId = RollWeapon(P.Tier);
			{
				// Floor loot rarity: mostly grey and green; high-tier spots are better.
				static const float FloorRarity[5] = { 45.f, 30.f, 17.f, 6.f, 2.f };
				static const float HighRarity[5] = { 25.f, 35.f, 25.f, 11.f, 4.f };
				D.Rarity = FNRarity::Roll(Stream, P.Tier > 0 ? HighRarity : FloorRarity);
			}
			const FFNWeaponDef* Def = FNWeapons::Find(D.WeaponId);
			D.Amount = Def ? Def->MagSize : 0;
			AFNPickup::SpawnPickup(GetWorld(), D, P.Location);
			// Matching ammo next to it.
			if (Def)
			{
				FFNPickupData A;
				A.Type = EFNItemType::Ammo;
				A.AmmoType = Def->AmmoType;
				A.Amount = Def->AmmoType == EFNAmmoType::Shells ? 12 : Def->MagSize * 2;
				AFNPickup::SpawnPickup(GetWorld(), A, P.Location + FVector(45.f, 25.f, 0.f));
			}
			Spawned += 2;
			continue;
		}
		if (Roll < 0.68f)
		{
			D.Type = EFNItemType::Ammo;
			D.AmmoType = static_cast<EFNAmmoType>(Stream.RandRange(0, static_cast<int32>(EFNAmmoType::Count) - 1));
			D.Amount = D.AmmoType == EFNAmmoType::Shells ? 12 : (D.AmmoType == EFNAmmoType::Heavy ? 40 : 60);
		}
		else if (Roll < 0.85f)
		{
			D.Type = EFNItemType::Med;
			D.Amount = Stream.RandRange(1, 2);
		}
		else
		{
			D.Type = EFNItemType::Shield;
			D.Amount = Stream.RandRange(1, 2) + P.Tier;
		}
		AFNPickup::SpawnPickup(GetWorld(), D, P.Location);
		++Spawned;
	}
	UE_LOG(LogFNMatch, Display, TEXT("Loot: %d pickups from %d points (seed %d)."), Spawned, Points.Num(), Seed);
}

// ---------------------------------------------------------------- Zone

void AFNBRGameMode::StartZone()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS || ZonePhases.Num() == 0)
	{
		return;
	}
	ZoneStream.Initialize(FMath::Rand());

	// Centre: an actor tagged FNZoneCenter, otherwise the middle of the spawn and loot points.
	TArray<FVector> Points;
	FVector Center = FVector::ZeroVector;
	bool bHasCenter = false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("FNZoneCenter")))
		{
			Center = It->GetActorLocation();
			bHasCenter = true;
		}
		else if (It->IsA<APlayerStart>() || It->IsA<AFNLootPoint>())
		{
			Points.Add(It->GetActorLocation());
		}
	}
	if (!bHasCenter && Points.Num() > 0)
	{
		for (const FVector& P : Points) { Center += P; }
		Center /= Points.Num();
	}
	float Radius = 5000.f;
	for (const FVector& P : Points)
	{
		Radius = FMath::Max(Radius, FVector::Dist2D(P, Center) + ZoneStartMargin);
	}
	const float MapRadius = FMath::Min(Radius, MaxInitialZoneRadius);

	// Scale with the lobby size: fewer players -> smaller start circle somewhere on the map, faster zone.
	const float Alpha = ZoneFullLobbyPlayers > ZoneSmallLobbyPlayers
		? FMath::Clamp(float(ParticipantsAtStart - ZoneSmallLobbyPlayers) / float(ZoneFullLobbyPlayers - ZoneSmallLobbyPlayers), 0.f, 1.f) : 1.f;
	InitialZoneRadius = FMath::Max(ZoneMinStartRadius, MapRadius * FMath::Lerp(ZoneSmallLobbyRadiusScale, 1.f, Alpha));
	ZoneTimeScale = FMath::Lerp(ZoneSmallLobbyTimeScale, ZoneFullLobbyTimeScale, Alpha);
	ZoneFormSecondsThisMatch = ZoneSmallLobbyFormSeconds > 0.f ? FMath::Lerp(ZoneSmallLobbyFormSeconds, ZoneFormSeconds, Alpha) : ZoneFormSeconds;
	if (InitialZoneRadius < MapRadius)
	{
		const float Room = MapRadius - InitialZoneRadius;
		Center += FRotator(0.f, ZoneStream.FRandRange(0.f, 360.f), 0.f).Vector() * ZoneStream.FRandRange(0.f, Room * 0.7f);
	}
	float TotalSeconds = 0.f;
	for (const FFNZonePhase& P : ZonePhases)
	{
		TotalSeconds += (P.WaitSeconds + P.ShrinkSeconds) * ZoneTimeScale;
	}
	TotalSeconds += ZoneFormSecondsThisMatch;
	UE_LOG(LogFNMatch, Display, TEXT("Zone: %d players, map radius %.0f m, start radius %.0f m, time scale %.2f, storm forms after %.0f s, last circle after %.1f min"),
		ParticipantsAtStart, MapRadius / 100.f, InitialZoneRadius / 100.f, ZoneTimeScale, ZoneFormSecondsThisMatch, TotalSeconds / 60.f);
	GS->bZoneActive = true;
	GS->ZoneNumPhases = ZonePhases.Num();
	SetupZonePhase(0, Center, InitialZoneRadius);
}

void AFNBRGameMode::SetupZonePhase(int32 Index, const FVector& FromCenter, float FromRadius)
{
	AFNGameState* GS = GetFNGameState();
	if (!GS || !ZonePhases.IsValidIndex(Index))
	{
		return;
	}
	const FFNZonePhase& P = ZonePhases[Index];
	const float NewRadius = InitialZoneRadius * P.RadiusFraction;
	// The new circle lies fully inside the old one.
	const float MaxShift = FMath::Max(0.f, FromRadius - NewRadius);
	const FVector Shift = FRotator(0.f, ZoneStream.FRandRange(0.f, 360.f), 0.f).Vector() * ZoneStream.FRandRange(0.f, MaxShift);
	const float Now = GS->GetServerWorldTimeSeconds();

	GS->ZonePhaseIndex = Index;
	GS->ZoneStartCenter = FromCenter;
	GS->ZoneStartRadius = FromRadius;
	GS->ZoneEndCenter = FromCenter + Shift;
	GS->ZoneEndRadius = NewRadius;
	// Phase 1: the storm first "forms" (nothing shown, whole island safe), then the first safe zone appears.
	GS->ZoneRevealTime = Index == 0 ? Now + ZoneFormSecondsThisMatch : Now;
	GS->ZoneShrinkStartTime = GS->ZoneRevealTime + P.WaitSeconds * ZoneTimeScale;
	GS->ZoneShrinkEndTime = GS->ZoneShrinkStartTime + P.ShrinkSeconds * ZoneTimeScale;
	GS->ZoneDamagePerSecond = P.DamagePerSecond;
	GS->ForceNetUpdate();
}

void AFNBRGameMode::TickZone()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS || !GS->bZoneActive)
	{
		return;
	}
	if (GS->GetServerWorldTimeSeconds() >= GS->ZoneShrinkEndTime && GS->ZonePhaseIndex + 1 < ZonePhases.Num())
	{
		SetupZonePhase(GS->ZonePhaseIndex + 1, GS->ZoneEndCenter, GS->ZoneEndRadius);
		UE_LOG(LogFNMatch, Display, TEXT("Zone phase %d: shown now, closes in %.0f s over %.0f s to r=%.0f m, %.0f dmg/s"), GS->ZonePhaseIndex + 1,
			GS->GetSecondsUntilShrink(), GS->ZoneShrinkEndTime - GS->ZoneShrinkStartTime, GS->ZoneEndRadius / 100.f, GS->ZoneDamagePerSecond);
		if (!GS->IsRespawnActive())
		{
			// Respawn window just closed: anyone still waiting is out now, not 20 s later with a refused respawn.
			EliminateAllWaitingPlayers();
		}
	}
	// Damage outside (called once per second). The zone ignores shields. Nobody is hurt before the first
	// shrink starts, so players who spawned outside have time to run in.
	const bool bZoneHurts = !(GS->ZonePhaseIndex == 0 && GS->GetServerWorldTimeSeconds() < GS->ZoneShrinkStartTime);
	TArray<AFNCharacter*> Outside, Drowning;
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || !It->GetController())
		{
			continue;
		}
		if (bZoneHurts && !GS->IsInsideZone(It->GetActorLocation()))
		{
			Outside.Add(*It);
		}
		if (It->IsHeadUnderWater())
		{
			Drowning.Add(*It);
		}
	}
	for (AFNCharacter* Char : Outside)
	{
		Char->Health->ApplyDamage(GS->ZoneDamagePerSecond, nullptr, TEXT("Zone"), false, true);
	}
	for (AFNCharacter* Char : Drowning)
	{
		Char->Health->ApplyDamage(WaterDamagePerSecond, nullptr, TEXT("Water"), false, true);
	}
}

// ---------------------------------------------------------------- Automated self-test (development only)

APlayerController* AFNBRGameMode::AutoTestPlayer(int32 Index) const
{
	int32 i = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++i)
	{
		if (i == Index)
		{
			return It->Get();
		}
	}
	return nullptr;
}

void AFNBRGameMode::AutoTestCommand(int32 PlayerIndex, const FString& Command)
{
	if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(AutoTestPlayer(PlayerIndex)))
	{
		if (PC->IsLocalController())
		{
			if (Command == TEXT("dump")) { PC->FNDebugDump(); }
			else if (Command == TEXT("fire")) { PC->FNDebugFire(); }
			else { PC->ClientDebugCommand(Command); }   // runs locally on the host
		}
		else
		{
			PC->ClientDebugCommand(Command);
		}
	}
}

void AFNBRGameMode::AutoTestFireBurst(int32 PlayerIndex)
{
	for (int32 k = 0; k < 3; ++k)
	{
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, PlayerIndex]()
		{
			AutoTestCommand(PlayerIndex, TEXT("fire"));
		}), 0.05f + k * 0.3f, false);
	}
}

void AFNBRGameMode::AutoTestStep()
{
	const EFNMatchPhase Phase = GetPhase();
	const int32 Players = CountPlayers();
	auto DumpAll = [this, Players]()
	{
		for (int32 i = 0; i < Players; ++i)
		{
			AutoTestCommand(i, TEXT("dump"));
		}
	};

	if (AutoTestTick < 0)
	{
		if (Phase == EFNMatchPhase::WaitingForPlayers && Players >= (bRadioTest ? 3 : 2))
		{
			UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest: lobby with %d players"), Players);
			DumpAll();
			ForceStart();
			AutoTestTick = 0;
		}
		return;
	}
	if (Phase == EFNMatchPhase::Countdown)
	{
		return;
	}
	const int32 T = ++AutoTestTick;
	if (bRadioTest)
	{
		RadioTestStep(T);
		return;
	}
	// The shooter is the first remote client, the victim the second one.
	const int32 Shooter = Players >= 2 ? 1 : 0;
	const int32 Victim = Players >= 3 ? 2 : 0;
	AFNCharacter* ShooterChar = Cast<AFNCharacter>(AutoTestPlayer(Shooter) ? AutoTestPlayer(Shooter)->GetPawn() : nullptr);

	if (T == 2)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: match running"), T);
		DumpAll();
	}
	else if (T == 4)
	{
		AutoTestCommand(Shooter, TEXT("walk"));
	}
	else if (T == 3)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: pickups"), T);
		if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(AutoTestPlayer(Shooter)))
		{
			for (int32 k = 0; k < 4; ++k)
			{
				PC->DebugPickupOnServer();
			}
		}
	}
	else if (T == 5)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: line up, give rifle, shield on victim"), T);
		DumpAll();
		FVector Base = FVector::ZeroVector;
		if (APawn* P0 = AutoTestPlayer(0) ? AutoTestPlayer(0)->GetPawn() : nullptr)
		{
			Base = P0->GetActorLocation();
		}
		for (int32 i = 0; i < Players; ++i)
		{
			APlayerController* PC = AutoTestPlayer(i);
			AFNCharacter* Char = PC ? Cast<AFNCharacter>(PC->GetPawn()) : nullptr;
			if (!Char)
			{
				continue;
			}
			// Put each player on solid ground near the first one (spawns can be on roofs or next to walls).
			FVector Spot = Base + FVector(i == Victim && i != Shooter ? 1300.f : 800.f * i, 0.f, 0.f);
			FHitResult Ground;
			FCollisionQueryParams GP(SCENE_QUERY_STAT(FNAutoTestGround), false);
			for (APlayerController* Other : { AutoTestPlayer(0), PC })
			{
				if (Other && Other->GetPawn()) { GP.AddIgnoredActor(Other->GetPawn()); }
			}
			if (GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0, 0, 400.f), Spot - FVector(0, 0, 3000.f), ECC_Visibility, GP))
			{
				Spot = Ground.ImpactPoint + FVector(0, 0, 100.f);
			}
			else
			{
				Spot = Base + FVector(0, 120.f * i, 0.f);
			}
			const bool bMoved = Char->TeleportTo(Spot, FRotator::ZeroRotator);
			UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest: player %d to %s (%s)"), i, *Spot.ToCompactString(), bMoved ? TEXT("ok") : TEXT("blocked"));
			if (i == Shooter)
			{
				Char->GiveWeapon(TEXT("Rifle"), 60);
			}
			if (i == Victim)
			{
				Char->Health->Heal(0.f, 50.f);
			}
		}
	}
	else if (T == 6)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: zone shrink now"), T);
		if (AFNGameState* GS = GetFNGameState())
		{
			const float Now = GS->GetServerWorldTimeSeconds();
			GS->ZoneShrinkStartTime = Now;
			GS->ZoneRevealTime = FMath::Min(GS->ZoneRevealTime, Now);
			GS->ZoneShrinkEndTime = Now + 5.f;
		}
	}
	else if (T == 12 || T == 17)
	{
		AFNGameState* GS = GetFNGameState();
		AFNCharacter* V = Cast<AFNCharacter>(AutoTestPlayer(Victim) ? AutoTestPlayer(Victim)->GetPawn() : nullptr);
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: zone r=%.0f victim hp=%.0f sh=%.0f inside=%d"), T, GS ? GS->GetZoneRadius() : -1.f,
			V ? V->Health->Health : -1.f, V ? V->Health->Shield : -1.f, (GS && V) ? GS->IsInsideZone(V->GetActorLocation()) : -1);
		DumpAll();
		if (V && GS)
		{
			// T12: step outside the zone; T17: come back in.
			const FVector Center = GS->GetZoneCenter();
			const FVector Back = AutoTestPlayer(Shooter) && AutoTestPlayer(Shooter)->GetPawn() ? AutoTestPlayer(Shooter)->GetPawn()->GetActorLocation() + FVector(500.f, 0.f, 0.f) : Center;
			V->TeleportTo(T == 12 ? Center + FVector(GS->GetZoneRadius() + 1500.f, 0.f, 100.f) : Back, FRotator::ZeroRotator);
		}
	}
	else if (T >= 18 && T <= 23)
	{
		AutoTestFireBurst(Shooter);
	}
	else if (T == 25)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: after first fight (respawn on)"), T);
		DumpAll();
		SetRespawnEnabled(false);
	}
	else if (T >= 26 && T <= 36 && Phase == EFNMatchPhase::InProgress)
	{
		if (ShooterChar && ShooterChar->Inventory->GetActiveMag() < 4)
		{
			ShooterChar->GiveWeapon(TEXT("Rifle"), 60);
		}
		AutoTestFireBurst(Shooter);
	}
	else if (T == 38)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: results"), T);
		DumpAll();
	}
	else if (T == 50)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest[%d]: back in lobby"), T);
		DumpAll();
		UE_LOG(LogFNMatch, Display, TEXT("FNAutoTest: DONE"));
		bAutoTest = false;
	}
}

void AFNBRGameMode::RadioTestStep(int32 T)
{
	// One step per second. Player 0 = host, 1 and 2 = remote clients (their commands go through the real RPCs).
	// Expected results are in the log as "FNRadioTest[T] expect ..."; the clients log "FNRadio result: <n>".
	AFNGameState* GS = GetFNGameState();
	const int32 Players = CountPlayers();
	auto Cmd = [this](int32 P, const FString& C) { AutoTestCommand(P, C); };
	auto Expect = [T](const TCHAR* What) { UE_LOG(LogFNMatch, Display, TEXT("FNRadioTest[%d] expect %s"), T, What); };
	auto DumpRadio = [&]() { for (int32 i = 0; i < Players; ++i) { Cmd(i, TEXT("radiodump")); } };
	switch (T)
	{
	case 1:
		UE_LOG(LogFNMatch, Display, TEXT("FNRadioTest: start, %d players, phase %s"), Players, *UEnum::GetValueAsString(GetPhase()));
		SetRespawnEnabled(false);
		DumpRadio();
		break;
	case 2:  Expect(TEXT("client1 Sent (0)"));                        Cmd(1, TEXT("radio 0 0 0")); break;
	case 3:  Expect(TEXT("client1 PlayerCooldown (6)"));              Cmd(1, TEXT("radio 0 1 1")); break;
	case 4:  Expect(TEXT("client2 NetworkBusy (9)"));                 Cmd(2, TEXT("radio 1 3 7")); break;
	case 5:  Expect(TEXT("client2 InvalidMessage (5): POI template + sector")); Cmd(2, TEXT("radio 1 0 8")); break;
	case 6:  Expect(TEXT("client2 InvalidMessage (5): unknown id"));  Cmd(2, TEXT("radio 1 200 0")); break;
	case 7:  Expect(TEXT("client2 TooFar (4)"));                      Cmd(2, TEXT("radiofar 3 0 2")); break;
	case 14: Expect(TEXT("client2 TransmitterCooldown (8) at transmitter 0")); Cmd(2, TEXT("radio 0 3 7")); break;
	case 15: Expect(TEXT("client2 Sent (0) at transmitter 1"));       Cmd(2, TEXT("radio 1 3 7")); break;
	case 17:
		Expect(TEXT("every machine has 2 log entries, client1 uses 1, client2 uses 1"));
		DumpRadio();
		break;
	case 18:
		Expect(TEXT("client1 eliminated"));
		if (APlayerController* PC = AutoTestPlayer(1))
		{
			if (AFNCharacter* C = Cast<AFNCharacter>(PC->GetPawn()))
			{
				C->Health->ApplyDamage(1000.f, nullptr, NAME_None, false, true);
			}
		}
		break;
	case 20: Expect(TEXT("client1 NotAlive (2)"));                     Cmd(1, TEXT("radiofar 2 0 1")); break;
	case 27:
		Expect(TEXT("a NETWORK report within 2 s"));
		if (GS) { GS->RadioNextAutoTime = GS->GetServerWorldTimeSeconds(); }
		break;
	case 30:
		Expect(TEXT("3 log entries everywhere"));
		DumpRadio();
		break;
	case 40:
		// Host plays too: transmit from the host (local RPC path).
		Expect(TEXT("host Sent (0)"));
		Cmd(0, TEXT("radio 3 2 2"));   // transmitter 3: the automatic report may have used any other one
		break;
	case 43:
		Expect(TEXT("match ends"));
		ForceEnd();
		break;
	case 45: Expect(TEXT("client2 NotInMatch (1)"));                   Cmd(2, TEXT("radio 3 5 5")); break;
	case 46: DumpRadio(); break;
	default:
		break;
	}
	if (T > 46 && GetPhase() == EFNMatchPhase::WaitingForPlayers && T < 200)
	{
		UE_LOG(LogFNMatch, Display, TEXT("FNRadioTest[%d]: back in lobby, starting match 2"), T);
		ForceStart();
		AutoTestTick = 200;
	}
	if (T == 209)
	{
		Expect(TEXT("match 2: radio log cleared, uses 0 for everyone"));
		DumpRadio();
	}
	if (T == 210)
	{
		Expect(TEXT("client1 Sent (0) in match 2 (quota reset)"));
		Cmd(1, TEXT("radio 4 0 5"));
	}
	if (T == 212)
	{
		DumpRadio();
		UE_LOG(LogFNMatch, Display, TEXT("FNRadioTest: DONE"));
		bAutoTest = false;
	}
}

// ---------------------------------------------------------------- Resurgence

bool AFNBRGameMode::PickRespawnTransform(FTransform& Out) const
{
	const AFNGameState* GS = GetFNGameState();
	TArray<FTransform> Inside, All;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		FTransform T = It->GetActorTransform();
		T.SetRotation(FRotator(0.f, T.Rotator().Yaw, 0.f).Quaternion());
		All.Add(T);
		if (!GS || GS->IsInsideZone(T.GetLocation()))
		{
			// Not right next to a living player.
			bool bClear = true;
			for (TActorIterator<AFNCharacter> C(GetWorld()); C; ++C)
			{
				if (!C->IsDead() && FVector::Dist(C->GetActorLocation(), T.GetLocation()) < 4000.f)
				{
					bClear = false;
					break;
				}
			}
			if (bClear)
			{
				Inside.Add(T);
			}
		}
	}
	const TArray<FTransform>& Pool = Inside.Num() > 0 ? Inside : All;
	if (Pool.Num() == 0)
	{
		return false;
	}
	Out = Pool[FMath::RandRange(0, Pool.Num() - 1)];
	if (GS && !GS->IsInsideZone(Out.GetLocation()))
	{
		// Every start is outside the circle: drop in at the zone centre instead.
		Out.SetLocation(GS->GetZoneCenter() + FVector(FMath::FRandRange(-1500.f, 1500.f), FMath::FRandRange(-1500.f, 1500.f), 3000.f));
	}
	return true;
}

void AFNBRGameMode::RespawnInMatch(TWeakObjectPtr<AController> Controller)
{
	AController* C = Controller.Get();
	AFNGameState* GS = GetFNGameState();
	AFNPlayerState* PS = C ? C->GetPlayerState<AFNPlayerState>() : nullptr;
	// The timer was armed when the player died; clear it first, or the HUD counts down forever
	// when the respawn is refused (match over, or the storm reached the respawn cutoff meanwhile).
	if (PS)
	{
		PS->RespawnAtServerTime = 0.f;
		PS->ForceNetUpdate();
	}
	if (!C || !GS || !PS || GS->Phase != EFNMatchPhase::InProgress || C->GetPawn())
	{
		return;
	}
	FTransform Spawn;
	if (!GS->IsRespawnActive() || !PickRespawnTransform(Spawn))
	{
		// The respawn window closed while this player waited (or there is nowhere to put them). Before this fix
		// they stayed "alive" without a body: the match could not end, and a bodyless player could even win.
		EliminateWaitingPlayer(PS);
		return;
	}
	const bool bDrop = bDeployFromSky && RespawnDeployHeight > 0.f;
	if (bDrop)
	{
		Spawn.AddToTranslation(FVector(0.f, 0.f, RespawnDeployHeight));
	}
	if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(C))
	{
		PC->SetSpectateTarget(nullptr);
	}
	RestartPlayerAtTransform(C, Spawn);
	if (AFNCharacter* Char = Cast<AFNCharacter>(C->GetPawn()))
	{
		Char->ResetForMatch(true);
		if (!RespawnWeapon.IsNone())
		{
			Char->GiveWeapon(RespawnWeapon, 24);
		}
		if (bDrop)
		{
			Char->StartDeploy();
		}
	}
	// Anyone who was watching this player keeps watching their killer; nothing else to do.
	PS->ForceNetUpdate();
	UE_LOG(LogFNMatch, Display, TEXT("%s respawned (death %d)"), *PS->GetPlayerName(), PS->Deaths);
}

void AFNBRGameMode::EliminateWaitingPlayer(AFNPlayerState* PS)
{
	AFNGameState* GS = GetFNGameState();
	if (!PS || !GS || GS->Phase != EFNMatchPhase::InProgress || !PS->bAlive)
	{
		return;
	}
	if (const AController* C = Cast<AController>(PS->GetOwner()))
	{
		if (const AFNCharacter* Char = Cast<AFNCharacter>(C->GetPawn()); Char && !Char->IsDead())
		{
			return;   // has a living body: not waiting
		}
	}
	UpdateAliveCount();
	PS->Placement = FMath::Max(1, GS->AliveCount);
	PS->bAlive = false;
	PS->RespawnAtServerTime = 0.f;
	PS->ForceNetUpdate();
	UE_LOG(LogFNMatch, Display, TEXT("%s is out: respawn window closed (placement %d)"), *PS->GetPlayerName(), PS->Placement);
	UpdateAliveCount();
	CheckWinCondition();
}

void AFNBRGameMode::EliminateAllWaitingPlayers()
{
	AFNGameState* GS = GetFNGameState();
	if (!GS)
	{
		return;
	}
	TArray<AFNPlayerState*> Waiting;
	for (APlayerState* P : GS->PlayerArray)
	{
		AFNPlayerState* PS = Cast<AFNPlayerState>(P);
		if (PS && PS->bAlive && PS->RespawnAtServerTime > 0.f)
		{
			Waiting.Add(PS);
		}
	}
	for (AFNPlayerState* PS : Waiting)
	{
		EliminateWaitingPlayer(PS);
	}
}

// ---------------------------------------------------------------- Lobby

void AFNBRGameMode::SetPlayerReady(AFNPlayerState* PS, bool bReady)
{
	const EFNMatchPhase Phase = GetPhase();
	if (!PS || (Phase != EFNMatchPhase::WaitingForPlayers && Phase != EFNMatchPhase::Countdown))
	{
		return;
	}
	PS->bReady = bReady;
	PS->ForceNetUpdate();
	UE_LOG(LogFNMatch, Display, TEXT("Lobby: %s %s"), *PS->GetPlayerName(), bReady ? TEXT("is ready") : TEXT("is not ready"));
}

void AFNBRGameMode::SetPostMatchChoice(AFNPlayerState* PS, uint8 Choice)
{
	const EFNMatchPhase Phase = GetPhase();
	if (!PS || Choice > 2 || (Phase != EFNMatchPhase::Ended && Phase != EFNMatchPhase::InProgress))
	{
		return;
	}
	PS->PostMatchChoice = Choice;
	PS->ForceNetUpdate();
	UE_LOG(LogFNMatch, Display, TEXT("End screen: %s chose %s"), *PS->GetPlayerName(), Choice == 1 ? TEXT("play again") : TEXT("return to lobby"));
}

void AFNBRGameMode::SetPlayerSkin(AController* C, int32 SkinIndex)
{
	AFNPlayerState* PS = C ? C->GetPlayerState<AFNPlayerState>() : nullptr;
	if (!PS || SkinIndex < 0 || SkinIndex >= AFNCharacter::NumSkinChoices)
	{
		return;
	}
	PS->PreferredSkin = SkinIndex;
	PS->ForceNetUpdate();
	if (AFNCharacter* Char = Cast<AFNCharacter>(C->GetPawn()))
	{
		Char->SetSkinServer(SkinIndex);
	}
}

bool AFNBRGameMode::AllPlayersReady() const
{
	const AFNGameState* GS = GetFNGameState();
	int32 Count = 0;
	for (const APlayerState* P : GS ? GS->PlayerArray : TArray<TObjectPtr<APlayerState>>())
	{
		const AFNPlayerState* PS = Cast<AFNPlayerState>(P);
		if (!PS || !IsValid(PS->GetOwner()))
		{
			continue;
		}
		if (!PS->bReady)
		{
			return false;
		}
		++Count;
	}
	return Count > 0;
}

bool AFNBRGameMode::AllPlayersChose() const
{
	const AFNGameState* GS = GetFNGameState();
	int32 Count = 0;
	for (const APlayerState* P : GS ? GS->PlayerArray : TArray<TObjectPtr<APlayerState>>())
	{
		const AFNPlayerState* PS = Cast<AFNPlayerState>(P);
		if (!PS || !IsValid(PS->GetOwner()))
		{
			continue;
		}
		if (PS->PostMatchChoice == 0)
		{
			return false;
		}
		++Count;
	}
	return Count > 0;
}
