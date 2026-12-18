#include "FNBRPlayerController.h"
#include "FNBuildings.h"
#include "FNLootChest.h"
#include "FNRadio.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FNRadioTransmitter.h"
#include "FNRadioWidget.h"

#include "FNAudio.h"
#include "FNHUD.h"
#include "FNHudWidget.h"
#include "FNBRGameMode.h"
#include "FNCharacter.h"
#include "FNGameState.h"
#include "FNHealthComponent.h"
#include "FNInventoryComponent.h"
#include "FNPickup.h"
#include "FNPlayerState.h"
#include "FNMenuWidgets.h"
#include "FNPlaytestSessionSubsystem.h"
#include "FNPlaytestWidget.h"
#include "FNSettings.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GenericPlatform/GenericPlatformProcess.h"
#include "HAL/PlatformProcess.h"
#include "Net/UnrealNetwork.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSubsystemNames.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "UnrealClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "HAL/FileManager.h"

AFNBRPlayerController::AFNBRPlayerController()
{
	// The view target is managed here while dead.
	bAutoManageActiveCameraTarget = true;
}

void AFNBRPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFNBRPlayerController, SpectateTarget, COND_OwnerOnly);
}

void AFNBRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		// Spectate cycling. The controller's input component is processed BEFORE the pawn's, so these must not
		// consume the mouse buttons, or the pawn never gets fire (LMB) and aim (RMB). The handlers do nothing with a pawn.
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AFNBRPlayerController::OnSpectateNext).bConsumeInput = false;
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AFNBRPlayerController::OnSpectatePrevious).bConsumeInput = false;
		InputComponent->BindKey(EKeys::F9, IE_Pressed, this, &AFNBRPlayerController::OnOpenDiscord);
		InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AFNBRPlayerController::OnToggleControlsHint);
		InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AFNBRPlayerController::OnToggleBigMap);
		FInputKeyBinding& Esc = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AFNBRPlayerController::OnEscape);
		Esc.bExecuteWhenPaused = true;
		Esc.bConsumeInput = true;
	}
}

static TAutoConsoleVariable<int32> CVarFNMenuInEditor(TEXT("fn.MenuInEditor"), 0, TEXT("1 = show the main menu in standalone Play in the editor."));
static TAutoConsoleVariable<int32> CVarFNMenuPage(TEXT("fn.MenuStartPage"), 0, TEXT("Screenshots: main menu page on open (0 main, 1 play, 2 feedback, 3 settings); 4 = open the pause menu in a match."));

namespace
{
	/** Editor only: Saved/FNDebugMenu.txt holds a page number (see fn.MenuStartPage) for menu screenshots; -1 when absent. */
	int32 EditorDebugMenuPage()
	{
#if WITH_EDITOR
		FString Txt;
		if (GIsEditor && FFileHelper::LoadFileToString(Txt, *(FPaths::ProjectSavedDir() / TEXT("FNDebugMenu.txt"))))
		{
			return FCString::Atoi(*Txt.TrimStartAndEnd());
		}
#endif
		return -1;
	}
	const TCHAR* SildholmenMap = TEXT("/Game/FallNight/Playtest/L_FN_Sildholmen");
	const TCHAR* SeaPath = TEXT("/Game/FallNight/Audio/Ambient/A_FN_Sea_Loop.A_FN_Sea_Loop");
	const TCHAR* WindPath = TEXT("/Game/FallNight/Audio/Ambient/A_FN_Wind_Loop.A_FN_Wind_Loop");
	const TCHAR* MenuMusicPath = TEXT("/Game/FallNight/Audio/Lyra/Music/mx_v1_amb_chord-a_long-pad_01.mx_v1_amb_chord-a_long-pad_01");
	constexpr float SeaVolume = 0.32f;
	constexpr float WindVolume = 0.22f;
	constexpr float MenuMusicVolume = 0.55f;
}

void AFNBRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
	{
		S->ApplyGameSettings();
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FNFlyTour")))
	{
		// Test: start the camera tour once the match has started (the pawn changes at match start).
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { FNFlyTour(45); }), 45.f, false);
	}
	// Ambience bed for the whole island (synthesised sea and wind loops).
	SeaLoop = FNAudio::Loop2D(GetWorld(), SeaPath, SeaVolume, EFNVolume::Effects);
	WindLoop = FNAudio::Loop2D(GetWorld(), WindPath, WindVolume, EFNVolume::Effects);
	if (ShouldShowMainMenu())
	{
		OpenMainMenu();
	}
	else if ((EditorDebugMenuPage() >= 0 ? EditorDebugMenuPage() : CVarFNMenuPage.GetValueOnGameThread()) == 4)
	{
		SetPauseMenuOpen(true);
	}
	else if (EditorDebugMenuPage() == 5)
	{
		TogglePlaytestPanel();
	}
}

void AFNBRPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	for (UAudioComponent* C : { SeaLoop.Get(), WindLoop.Get(), MusicLoop.Get(), ZoneLoop.Get() })
	{
		if (C) { C->Stop(); }
	}
	if (MenuCamera)
	{
		MenuCamera->Destroy();
	}
	Super::EndPlay(Reason);
}

bool AFNBRPlayerController::ShouldShowMainMenu() const
{
	if (GetNetMode() != NM_Standalone || FParse::Param(FCommandLine::Get(), TEXT("FNAutoTest")) || FParse::Param(FCommandLine::Get(), TEXT("NoMenu")))
	{
		return false;
	}
	const int32 Dbg = EditorDebugMenuPage();
	return !GIsEditor || (Dbg >= 0 && Dbg <= 3) || CVarFNMenuInEditor.GetValueOnGameThread() != 0;
}

void AFNBRPlayerController::OpenMainMenu()
{
	MainMenu = CreateWidget<UFNMainMenuWidget>(this, UFNMainMenuWidget::StaticClass());
	if (!MainMenu)
	{
		return;
	}
	MainMenu->AddToViewport(50);
	if (PlaytestWidget)
	{
		PlaytestWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	MenuCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(FVector(0, 0, 6000.f)), P);
	if (MenuCamera)
	{
		MenuCamera->GetCameraComponent()->SetFieldOfView(70.f);
		MenuCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	MainMenu->OpenDebugPage(EditorDebugMenuPage() >= 0 ? EditorDebugMenuPage() : CVarFNMenuPage.GetValueOnGameThread());
	MenuOrbitDeg = 200.f;
	UpdateMenuCamera(0.f);
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(MainMenu->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	MusicLoop = FNAudio::Loop2D(GetWorld(), MenuMusicPath, MenuMusicVolume, EFNVolume::Music);
	if (MusicLoop)
	{
		MusicLoop->FadeIn(3.f, MenuMusicVolume * FNAudio::Vol(EFNVolume::Music));
	}
}

void AFNBRPlayerController::UpdateMenuCamera(float DeltaTime)
{
	if (!MenuCamera)
	{
		return;
	}
	// Slow orbit around the town, looking slightly down at the harbour.
	MenuOrbitDeg = FMath::Fmod(MenuOrbitDeg + DeltaTime * 1.6f, 360.f);
	const float Rad = FMath::DegreesToRadians(MenuOrbitDeg);
	const FVector Focus(0.f, 0.f, 600.f);
	const FVector Pos = Focus + FVector(FMath::Cos(Rad) * 23000.f, FMath::Sin(Rad) * 23000.f, 6200.f + 900.f * FMath::Sin(Rad * 2.f));
	MenuCamera->SetActorLocationAndRotation(Pos, (Focus - Pos).Rotation());
	if (GetViewTarget() != MenuCamera)
	{
		SetViewTarget(MenuCamera);
	}
}

void AFNBRPlayerController::UpdateCoast()
{
	APawn* P = GetPawn();
	AActor* View = GetViewTarget();
	const AFNCharacter* FNC = Cast<AFNCharacter>(P);
	if (!View || !GetWorld())
	{
		return;
	}
	const float SeaZ = FNC ? FNC->SeaLevel : 0.f;
	const FVector Origin = View->GetActorLocation();
	// Nearest water: radial downward traces. Water = nothing solid above the sea surface.
	float Nearest = 1e9f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FNCoast), false);
	Q.AddIgnoredActor(View);
	for (float R : { 600.f, 1800.f, 4500.f })
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = i * PI / 4.f;
			const FVector Pt = Origin + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f);
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Pt + FVector(0, 0, 3000.f), FVector(Pt.X, Pt.Y, SeaZ + 40.f), ECC_Visibility, Q);
			if (!bHit)
			{
				Nearest = FMath::Min(Nearest, R);
			}
		}
		if (Nearest < 1e8f) { break; }
	}
	if (Origin.Z < SeaZ + 150.f) { Nearest = 0.f; }
	const float Target = Nearest < 1e8f ? FMath::Lerp(1.f, 0.3f, FMath::Clamp((Nearest - 500.f) / 5000.f, 0.f, 1.f)) : 0.25f;
	CoastFactor = FMath::FInterpTo(CoastFactor, Target, 0.5f, 0.6f);
	// Gulls near the coast, only in-game (no menu camera).
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (!MainMenu && Target > 0.45f && Now >= NextGull)
	{
		NextGull = Now + FMath::FRandRange(7.f, 18.f);
		static const TCHAR* Gulls[] = {
			TEXT("/Game/FallNight/Audio/Ambient/A_FN_Gull_01.A_FN_Gull_01"), TEXT("/Game/FallNight/Audio/Ambient/A_FN_Gull_02.A_FN_Gull_02"),
			TEXT("/Game/FallNight/Audio/Ambient/A_FN_Gull_03.A_FN_Gull_03"), TEXT("/Game/FallNight/Audio/Ambient/A_FN_Gull_04.A_FN_Gull_04") };
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, Gulls[FMath::RandRange(0, 3)], nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			const float Ang = FMath::FRandRange(0.f, 2.f * PI);
			const float Dist = FMath::FRandRange(1500.f, 4000.f);
			const FVector At = Origin + FVector(FMath::Cos(Ang) * Dist, FMath::Sin(Ang) * Dist, FMath::FRandRange(800.f, 2000.f));
			FNAudio::PlayAt(GetWorld(), S, At, FNAudio::ERange::ShotNear, FMath::FRandRange(0.35f, 0.6f) * Target, FMath::FRandRange(0.92f, 1.08f));
		}
	}
}

void AFNBRPlayerController::UpdateZoneAudio(float DeltaTime)
{
	// Placeholder storm hum from a pitched-down Lyra room tone; swap the path when the Fab pack is in
	// (see Docs/Lyd_Fab_plan.md -> /Game/FallNight/Audio/Zone/A_FN_Zone_Hum_Loop).
	const TCHAR* ZoneLoopPath = TEXT("/Game/FallNight/Audio/Lyra/Ambience/Lyra_RoomTone_01.Lyra_RoomTone_01");
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	const AFNCharacter* Char = Cast<AFNCharacter>(GetPawn());
	const bool bOutside = GS && GS->Phase == EFNMatchPhase::InProgress && Char && !Char->IsDead() && !GS->IsInsideZone(Char->GetActorLocation());
	if (bOutside && !ZoneLoop)
	{
		ZoneLoop = FNAudio::Loop2D(GetWorld(), ZoneLoopPath, 0.f, EFNVolume::Effects, 0.55f);
	}
	if (!ZoneLoop)
	{
		return;
	}
	ZoneLoopVolume = FMath::FInterpTo(ZoneLoopVolume, bOutside ? 1.f : 0.f, DeltaTime, 2.5f);
	ZoneLoop->SetVolumeMultiplier(0.5f * ZoneLoopVolume * FNAudio::Vol(EFNVolume::Effects));
	if (!bOutside && ZoneLoopVolume < 0.02f)
	{
		ZoneLoop->Stop();
		ZoneLoop = nullptr;
		ZoneLoopVolume = 0.f;
	}
}

void AFNBRPlayerController::UpdateLoopVolumes(){
	const float Fx = FNAudio::Vol(EFNVolume::Effects);
	if (SeaLoop) { SeaLoop->SetVolumeMultiplier(SeaVolume * Fx * CoastFactor); }
	if (WindLoop) { WindLoop->SetVolumeMultiplier(WindVolume * Fx); }
	if (MusicLoop) { MusicLoop->SetVolumeMultiplier(MenuMusicVolume * FNAudio::Vol(EFNVolume::Music)); }
}

void AFNBRPlayerController::RestoreGameInput()
{
	if (LobbyWidget)
	{
		ApplyLobbyInputMode();
		return;
	}
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	// The end screen (ELIMINATED / MATCH OVER) can still be open behind the pause menu; it needs the
	// cursor, otherwise its buttons become unclickable for the rest of the match.
	if (const AFNHUD* H = Cast<AFNHUD>(GetHUD()))
	{
		if (H->GetHudWidget() && H->GetHudWidget()->WantsCursor())
		{
			SetShowMouseCursor(true);
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(Mode);
			return;
		}
	}
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
}

void AFNBRPlayerController::FNMap()
{
	OnToggleBigMap();
}

void AFNBRPlayerController::OnToggleBigMap()
{
	bBigMapOpen = !bBigMapOpen;
}

void AFNBRPlayerController::OnToggleControlsHint()
{
	if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
	{
		S->bShowControlsHint = !S->bShowControlsHint;
		S->SaveSettings();
	}
}

void AFNBRPlayerController::OnEscape()
{
	if (MainMenu)
	{
		return;
	}
	if (RadioWidget)
	{
		CloseRadioPanel();
		return;
	}
	SetPauseMenuOpen(!PauseMenu);
}

void AFNBRPlayerController::SetPauseMenuOpen(bool bOpen)
{
	if (MainMenu || bOpen == (PauseMenu != nullptr))
	{
		return;
	}
	if (bOpen && RadioWidget)
	{
		CloseRadioPanel();
	}
	if (bOpen)
	{
		PauseMenu = CreateWidget<UFNPauseMenuWidget>(this, UFNPauseMenuWidget::StaticClass());
		if (!PauseMenu)
		{
			return;
		}
		PauseMenu->AddToViewport(40);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(PauseMenu->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
		SetIgnoreLookInput(true);
	}
	else
	{
		PauseMenu->RemoveFromParent();
		PauseMenu = nullptr;
		RestoreGameInput();
	}
}

void AFNBRPlayerController::HostDirectMatch()
{
	UGameplayStatics::OpenLevel(this, FName(SildholmenMap), true, TEXT("listen"));
}

void AFNBRPlayerController::LeaveMatch()
{
	if (UFNPlaytestSessionSubsystem* S = GetGameInstance() ? GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>() : nullptr)
	{
		S->LeavePlaytestSession();
	}
	// Opening the map without ?listen ends hosting / disconnects, and shows the main menu again.
	UGameplayStatics::OpenLevel(this, FName(SildholmenMap), true);
}


void AFNBRPlayerController::SetSpectateTarget(APawn* Target)
{
	SpectateTarget = Target;
	ForceNetUpdate();
	if (IsLocalController() && !GetPawn() && Target)
	{
		SetViewTargetWithBlend(Target, 0.5f);
	}
}

void AFNBRPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController())
	{
		return;
	}
	if (FlyIndex != INDEX_NONE)
	{
		TickFlyTour(DeltaTime);
	}
	if (!DebugMoveInput.IsZero())
	{
		if (APawn* MP = GetPawn())
		{
			const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
			MP->AddMovementInput(Yaw.Vector(), DebugMoveInput.X);
			MP->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), DebugMoveInput.Y);
		}
	}
	if (StairIndex != INDEX_NONE)
	{
		TickStairTest(DeltaTime);
	}
	UpdateRadioPanel();
	if (MainMenu)
	{
		UpdateMenuCamera(DeltaTime);
	}
	{
		// Lobby screen: open in the warm-up phase unless the player chose WARM UP.
		const AFNGameState* LGS = GetWorld()->GetGameState<AFNGameState>();
		const bool bLobbyPhase = LGS && (LGS->Phase == EFNMatchPhase::WaitingForPlayers || LGS->Phase == EFNMatchPhase::Countdown);
		if (!bLobbyPhase)
		{
			bLobbyWarmup = false;
		}
		const bool bWant = ShouldShowLobby();
		if (bWant != (LobbyWidget != nullptr))
		{
			SetLobbyOpen(bWant);
		}
		if (LobbyWidget)
		{
			UpdateLobbyCamera(DeltaTime, false);
		}
	}
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= NextVolumeUpdate)
	{
		NextVolumeUpdate = Now + 0.25f;
		UpdateLoopVolumes();
	}
	UpdateZoneAudio(DeltaTime);
	if (Now >= NextCoastCheck)
	{
		NextCoastCheck = Now + 0.5f;
		UpdateCoast();
	}
	const bool bHasPawn = GetPawn() != nullptr;
	if (bHadPawn && !bHasPawn)
	{
		LastDeathTime = GetWorld()->GetTimeSeconds();
	}
	bHadPawn = bHasPawn;

	// Look at our own body for a moment, then follow the spectate target.
	if (!bHasPawn && SpectateTarget && GetWorld()->GetTimeSeconds() - LastDeathTime > 2.f && GetViewTarget() != SpectateTarget)
	{
		SetViewTargetWithBlend(SpectateTarget, 0.4f);
	}
}

void AFNBRPlayerController::OnSpectateNext()
{
	if (!GetPawn())
	{
		ServerSpectateCycle(true);
	}
}

void AFNBRPlayerController::OnSpectatePrevious()
{
	if (!GetPawn())
	{
		ServerSpectateCycle(false);
	}
}

void AFNBRPlayerController::ServerSpectateCycle_Implementation(bool bNext)
{
	if (GetPawn())
	{
		return;
	}
	if (const AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		SetSpectateTarget(GM->FindSpectateTarget(SpectateTarget, bNext));
	}
}

void AFNBRPlayerController::ClientHitConfirm_Implementation(bool bHeadshot, bool bKilled, float Damage)
{
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitHead = bHeadshot;
	bLastHitKill = bKilled;
	FFNDamageNumber N;
	N.Value = Damage;
	N.bHeadshot = bHeadshot;
	N.Time = LastHitTime;
	DamageNumbers.Add(N);
	if (DamageNumbers.Num() > 8)
	{
		DamageNumbers.RemoveAt(0);
	}
	FNAudio::HitConfirm(GetWorld(), bHeadshot, bKilled);
}

void AFNBRPlayerController::ClientTookDamage_Implementation(FVector_NetQuantize From, float Damage)
{
	LastDamageFrom = From;
	LastDamageTime = GetWorld()->GetTimeSeconds();
}

void AFNBRPlayerController::OnOpenDiscord()
{
	FPlatformProcess::LaunchURL(DiscordUrl, nullptr, nullptr);
}

void AFNBRPlayerController::FNStart()
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->ForceStart();
	}
	else
	{
		ClientMessage(TEXT("Bare den som hoster kan starte kampen."));
	}
}

void AFNBRPlayerController::FNEnd()
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->ForceEnd();
	}
}

void AFNBRPlayerController::FNReady(int32 bOn)
{
	ServerSetReady(bOn != 0);
}

void AFNBRPlayerController::FNPostMatch(int32 Choice)
{
	ServerSetPostMatchChoice((uint8)FMath::Clamp(Choice, 0, 2));
}

void AFNBRPlayerController::FNQuickPlay()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UFNPlaytestSessionSubsystem* Sessions = GI->GetSubsystem<UFNPlaytestSessionSubsystem>())
		{
			Sessions->QuickPlay();
		}
	}
}

void AFNBRPlayerController::FNRespawn(int32 bOn)
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->SetRespawnEnabled(bOn != 0);
	}
}

void AFNBRPlayerController::FNMinPlayers(int32 Count)
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->SetMinPlayers(Count);
	}
}

// ---------------------------------------------------------------- Test helpers

void AFNBRPlayerController::FNDebugFire()
{
	AFNCharacter* Me = Cast<AFNCharacter>(GetPawn());
	if (!Me)
	{
		return;
	}
	AFNCharacter* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != Me && !It->IsDead())
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
			if (D < BestDist)
			{
				BestDist = D;
				Best = *It;
			}
		}
	}
	if (Best)
	{
		Me->DebugFireAt(Best->GetActorLocation() + FVector(0, 0, 20.f));
		UE_LOG(LogTemp, Display, TEXT("FNDebug: %s fired at %s (%.0f m)"), *GetNameSafe(this), *GetNameSafe(Best), FMath::Sqrt(BestDist) / 100.f);
	}
}

void AFNBRPlayerController::FNDebugGive(FName WeaponId)
{
	ServerDebugGive(WeaponId);
}

void AFNBRPlayerController::ServerDebugGive_Implementation(FName WeaponId)
{
#if UE_BUILD_SHIPPING
	// The server must not grant weapons on request in a shipped build (a modified client can call this).
	return;
#endif
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->GiveWeapon(WeaponId, 60);
		UE_LOG(LogTemp, Display, TEXT("FNDebug: gave %s to %s"), *WeaponId.ToString(), *GetNameSafe(Me));
	}
}

void AFNBRPlayerController::FNDebugPose(int32 bAim, int32 bCrouch)
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSetPose(bAim != 0, bCrouch != 0);
	}
}

void AFNBRPlayerController::FNDebugWatch(float AngleDeg, float Dist, float Height)
{
	if (WatchCamera)
	{
		WatchCamera->Destroy();
		WatchCamera = nullptr;
	}
	if (Dist <= 0.f)
	{
		SetViewTarget(GetPawn());
		return;
	}
	AFNCharacter* Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AFNCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == GetPawn() || It->IsDead() || !It->GetPlayerState())
		{
			continue; // only other players (not lobby dummies)
		}
		const float D = GetPawn() ? FVector::DistSquared(It->GetActorLocation(), GetPawn()->GetActorLocation()) : 0.f;
		if (D < Best)
		{
			Best = D;
			Target = *It;
		}
	}
	if (!Target)
	{
		// No other player: watch yourself (grip and animation checks with one player).
		Target = Cast<AFNCharacter>(GetPawn());
	}
	if (!Target)
	{
		return;
	}
	WatchCamera = GetWorld()->SpawnActor<ACameraActor>();
	if (!WatchCamera)
	{
		return;
	}
	WatchCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	WatchCamera->GetCameraComponent()->SetFieldOfView(60.f);
	const float A = FMath::DegreesToRadians(AngleDeg);
	const FVector Rel(Dist * FMath::Cos(A), Dist * FMath::Sin(A), Height);
	WatchCamera->AttachToComponent(Target->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	WatchCamera->SetActorRelativeLocation(Rel);
	// Look level at the target's axis at the camera's own height (hands and guns sit at different heights per pose).
	WatchCamera->SetActorRelativeRotation((FVector(0.f, 0.f, Height) - Rel).Rotation());
	SetViewTarget(WatchCamera);
}

void AFNBRPlayerController::FNGrip(FName WeaponId, float X, float Y, float Z, float Pitch, float Yaw, float Roll)
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSetGrip(WeaponId, FTransform(FRotator(Pitch, Yaw, Roll), FVector(X, Y, Z)));
	}
}

void AFNBRPlayerController::FNLeftGrip(FName WeaponId, float X, float Y, float Z)
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSetLeftGrip(WeaponId, FVector(X, Y, Z));
	}
}

void AFNBRPlayerController::FNHandDump()
{
	if (const AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugDumpHands();
	}
}

void AFNBRPlayerController::FNDebugPickup()
{
	ServerDebugPickup();
}

void AFNBRPlayerController::ServerDebugPickup_Implementation()
{
#if UE_BUILD_SHIPPING
	return;
#endif
	AFNCharacter* Me = Cast<AFNCharacter>(GetPawn());
	if (!Me)
	{
		return;
	}
	AFNPickup* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<AFNPickup> It(GetWorld()); It; ++It)
	{
		const float D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	if (Best)
	{
		UE_LOG(LogTemp, Display, TEXT("FNDebug: %s picks up %s"), *GetNameSafe(this), *Best->Data.GetLabel());
		Me->TeleportTo(Best->GetActorLocation() + FVector(0, 0, 100.f), Me->GetActorRotation());
		Me->DebugPickup(Best);
	}
}

void AFNBRPlayerController::FNDebugDump()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const AFNPlayerState* PS = GetPlayerState<AFNPlayerState>();
	const AFNCharacter* Me = Cast<AFNCharacter>(GetPawn());
	int32 Pickups = 0;
	for (TActorIterator<AFNPickup> It(GetWorld()); It; ++It)
	{
		++Pickups;
	}
	FString Inv = TEXT("no pawn");
	if (Me)
	{
		const UFNInventoryComponent* I = Me->Inventory;
		Inv = FString::Printf(TEXT("hp=%.0f sh=%.0f dead=%d dmgOn=%d slots=[%s:%d, %s:%d] active=%d ammo=[%d,%d,%d] meds=%d cells=%d action=%d"),
			Me->Health->Health, Me->Health->Shield, Me->Health->bDead, Me->Health->bCanTakeDamage,
			*I->Slots[0].WeaponId.ToString(), I->Slots[0].AmmoInMag, *I->Slots[1].WeaponId.ToString(), I->Slots[1].AmmoInMag, I->ActiveSlot,
			I->GetAmmo(EFNAmmoType::Light), I->GetAmmo(EFNAmmoType::Heavy), I->GetAmmo(EFNAmmoType::Shells), I->Meds, I->ShieldCells, (int32)I->Action);
	}
	if (Me && Me->WeaponMesh)
	{
		Inv += FString::Printf(TEXT(" weapon=%s socket=%s vis=%d wpos=%s mpos=%s"),
			*GetNameSafe(Me->WeaponMesh->GetSkeletalMeshAsset()), *Me->WeaponMesh->GetAttachSocketName().ToString(), Me->WeaponMesh->IsVisible(),
			*Me->WeaponMesh->GetComponentLocation().ToCompactString(), *Me->GetMesh()->GetComponentLocation().ToCompactString());
	}
	Inv += FString::Printf(TEXT(" deaths=%d respawnAt=%.0f"), PS ? PS->Deaths : -1, PS ? PS->RespawnAtServerTime : -1.f);
	Inv += FString::Printf(TEXT(" fps=%.0f"), 1.0 / FMath::Max(0.001, FApp::GetDeltaTime()));
	Inv += FString::Printf(TEXT(" heardShots=%d heardSteps=%d"), FNAudio::GetCount(GetWorld(), 0), FNAudio::GetCount(GetWorld(), 1));
	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	Inv += FString::Printf(TEXT(" pos=%s ctrlRot=%s camRot=%s"), Me ? *Me->GetActorLocation().ToCompactString() : TEXT("-"), *GetControlRotation().ToCompactString(), *CamRot.ToCompactString());
	UE_LOG(LogTemp, Display, TEXT("FNDump[%s %s]: phase=%d left=%.0f alive=%d players=%d zone=%d r=%.0f phaseIdx=%d | me: team=%d kills=%d aliveFlag=%d place=%d killedBy=%s | %s | pickups=%d view=%s feed=%d"),
		*GetNameSafe(this), HasAuthority() ? TEXT("server") : TEXT("client"),
		GS ? (int32)GS->Phase : -1, GS ? GS->GetPhaseSecondsLeft() : 0.f, GS ? GS->AliveCount : -1, GS ? GS->PlayerArray.Num() : -1,
		GS ? GS->bZoneActive : 0, GS ? GS->GetZoneRadius() : 0.f, GS ? GS->ZonePhaseIndex : -1,
		PS ? PS->TeamId : -1, PS ? PS->Kills : -1, PS ? PS->bAlive : 0, PS ? PS->Placement : -1, PS ? *PS->KilledBy : TEXT(""),
		*Inv, Pickups, *GetNameSafe(GetViewTarget()), GS ? GS->KillFeed.Num() : -1);
}

void AFNBRPlayerController::DebugPickupOnServer()
{
	ServerDebugPickup_Implementation();
}

void AFNBRPlayerController::ClientDebugCommand_Implementation(const FString& Command)
{
	if (Command == TEXT("dump"))
	{
		FNDebugDump();
	}
	else if (Command == TEXT("fire"))
	{
		FNDebugFire();
	}
	else if (Command.StartsWith(TEXT("radio")))
	{
		// "radio A M P" (teleport to transmitter A, send M/P), "radiofar A M P" (no teleport), "radiodump".
		TArray<FString> Args;
		Command.ParseIntoArrayWS(Args);
		if (Args[0] == TEXT("radiodump"))
		{
			FNRadioDump();
		}
		else if (Args.Num() >= 4)
		{
			FNRadioSend(FCString::Atoi(*Args[1]), FCString::Atoi(*Args[2]), FCString::Atoi(*Args[3]), Args[0] == TEXT("radio") ? 1 : 0);
		}
	}
	else if (Command == TEXT("walk"))
	{
		// Walk forward for two seconds through the normal movement input (tests footsteps on other machines).
		if (APawn* P = GetPawn())
		{
			TWeakObjectPtr<APawn> Weak(P);
			GetWorldTimerManager().SetTimer(WalkTimer, FTimerDelegate::CreateWeakLambda(this, [this, Weak]()
			{
				if (Weak.IsValid() && GetWorld() && GetWorld()->GetTimeSeconds() < WalkUntil)
				{
					Weak->AddMovementInput(Weak->GetActorForwardVector(), 1.f);
				}
				else
				{
					// 50 Hz timer that would otherwise tick for the rest of the session.
					GetWorldTimerManager().ClearTimer(WalkTimer);
				}
			}), 0.02f, true);
			WalkUntil = GetWorld()->GetTimeSeconds() + 2.5f;
		}
	}
}

void AFNBRPlayerController::FNDebugZoneNow()
{
	AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	if (GS && HasAuthority() && GS->bZoneActive)
	{
		const float Now = GS->GetServerWorldTimeSeconds();
		GS->ZoneShrinkStartTime = Now;
			GS->ZoneRevealTime = FMath::Min(GS->ZoneRevealTime, Now);
		GS->ZoneShrinkEndTime = Now + 5.f;
		GS->ForceNetUpdate();
	}
}

// ---------------------------------------------------------------------------------------------
// Fly tour (test): camera stops over the island and in/around every building, with timings.

void AFNBRPlayerController::BuildFlyStops()
{
	FlyStops.Reset();
	FBox Island(ForceInit);
	TArray<AStaticMeshActor*> Buildings;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		const FString Name = Mesh->GetName();
		if (Name.Contains(TEXT("Terreng")))
		{
			Island += It->GetComponentsBoundingBox();
		}
		if (Name.Contains(TEXT("Bygg")) || Name.Contains(TEXT("_Bld_")) || Name.Contains(TEXT("GuardTower")))
		{
			Buildings.Add(*It);
		}
	}
	if (!Island.IsValid)
	{
		Island = FBox(FVector(-30000.f, -30000.f, 0.f), FVector(30000.f, 30000.f, 5000.f));
	}
	const FVector C = Island.GetCenter();
	// 1) Aerial ring around the island looking in, then a grid over it looking down at 35 degrees.
	for (int32 A = 0; A < 360; A += 45)
	{
		const FVector Dir = FRotator(0.f, A, 0.f).Vector();
		const FVector L = C + Dir * (Island.GetExtent().GetMax() * 1.3f) + FVector(0, 0, 9000.f);
		FlyStops.Add({ L, (C - L).Rotation(), FString::Printf(TEXT("ring_%03d"), A) });
	}
	const float Step = 12000.f;
	for (float X = Island.Min.X + Step * 0.5f; X < Island.Max.X; X += Step)
	{
		for (float Y = Island.Min.Y + Step * 0.5f; Y < Island.Max.Y; Y += Step)
		{
			for (int32 Yaw = 0; Yaw < 360; Yaw += 90)
			{
				FlyStops.Add({ FVector(X, Y, Island.Max.Z + 4000.f), FRotator(-35.f, Yaw, 0.f),
					FString::Printf(TEXT("grid_%d_%d_%d"), FMath::RoundToInt(X / 100.f), FMath::RoundToInt(Y / 100.f), Yaw) });
			}
		}
	}
	// 2) Every building: one shot from outside (street height, looking at it) and two from inside (ground floor).
	Buildings.Sort([](const AStaticMeshActor& A, const AStaticMeshActor& B)
	{
		return A.GetActorLocation().X + A.GetActorLocation().Y * 0.01f < B.GetActorLocation().X + B.GetActorLocation().Y * 0.01f;
	});
	for (AStaticMeshActor* B : Buildings)
	{
		const FBox Box = B->GetComponentsBoundingBox();
		const FVector BC = Box.GetCenter();
		FVector Out = (BC - C).GetSafeNormal2D();
		if (Out.IsNearlyZero())
		{
			Out = FVector::ForwardVector;
		}
		const FString Id = FString::Printf(TEXT("%s_%s"), *B->GetStaticMeshComponent()->GetStaticMesh()->GetName(), *B->GetName());
		const FVector Ext = BC + Out * (Box.GetExtent().Size2D() + 1200.f);
		const FVector ExtL(Ext.X, Ext.Y, Box.Min.Z + 400.f);
		FlyStops.Add({ ExtL, (FVector(BC.X, BC.Y, Box.Min.Z + 400.f) - ExtL).Rotation(), TEXT("out_") + Id });
		const FVector In(BC.X, BC.Y, Box.Min.Z + 170.f);
		FlyStops.Add({ In, FRotator(-5.f, B->GetActorRotation().Yaw, 0.f), TEXT("in_a_") + Id });
		FlyStops.Add({ In, FRotator(-5.f, B->GetActorRotation().Yaw + 180.f, 0.f), TEXT("in_b_") + Id });
	}
	UE_LOG(LogTemp, Display, TEXT("FNFlyTour: %d stops (%d buildings), island %s"), FlyStops.Num(), Buildings.Num(), *Island.ToString());
}

void AFNBRPlayerController::FNFlyTour(int32 FramesPerStop)
{
	if (FlyIndex != INDEX_NONE)
	{
		FlyIndex = INDEX_NONE; // a second call stops the tour
		SetViewTarget(GetPawn());
		return;
	}
	FlyFramesPerStop = FMath::Max(FramesPerStop, 20);
	BuildFlyStops();
	FlyDir = FPaths::ProjectSavedDir() / TEXT("FlyTour");
	IFileManager::Get().MakeDirectory(*FlyDir, true);
	FlyCsv = TEXT("idx,label,x,y,z,first_ms,avg_ms,max_ms,game_ms,render_ms,gpu_ms,gpu_max_ms\n");
	if (!FlyCamera)
	{
		FlyCamera = GetWorld()->SpawnActor<ACameraActor>();
		FlyCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		FlyCamera->GetCameraComponent()->SetFieldOfView(90.f);
	}
	FlyIndex = 0;
	FlyFrame = 0;
}

void AFNBRPlayerController::TickFlyTour(float DeltaTime)
{
	if (!FlyStops.IsValidIndex(FlyIndex) || !FlyCamera)
	{
		FFileHelper::SaveStringToFile(FlyCsv, *(FlyDir / TEXT("tour.csv")));
		UE_LOG(LogTemp, Display, TEXT("FNFlyTour: done, %s"), *(FlyDir / TEXT("tour.csv")));
		FlyIndex = INDEX_NONE;
		SetViewTarget(GetPawn());
		if (FParse::Param(FCommandLine::Get(), TEXT("FNFlyTourQuit")))
		{
			ConsoleCommand(TEXT("quit"));
		}
		return;
	}
	const FFlyStop& S = FlyStops[FlyIndex];
	if (FlyFrame == 0)
	{
		FlyCamera->SetActorLocationAndRotation(S.Loc, S.Rot);
		SetViewTarget(FlyCamera);
		FlyFrameMs.Reset(); FlyGameMs.Reset(); FlyRenderMs.Reset(); FlyGpuMs.Reset();
		FlyFirstFrameMs = 0.f;
	}
	else if (GetViewTarget() != FlyCamera)
	{
		SetViewTarget(FlyCamera); // respawn/death can steal the view
	}
	const float FrameMs = FApp::GetDeltaTime() * 1000.f;
	if (FlyFrame >= 1 && FlyFrame <= 5)
	{
		FlyFirstFrameMs = FMath::Max(FlyFirstFrameMs, FrameMs); // hitch right after the jump (streaming, shader/PSO compiles)
	}
	const int32 Settle = 15;
	if (FlyFrame > Settle && FlyFrame < FlyFramesPerStop - 4)
	{
		// Stops before the screenshot frame: a screenshot itself costs ~250 ms and is not a game hitch.
		FlyFrameMs.Add(FrameMs);
		FlyGameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		FlyRenderMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
		FlyGpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	}
	if (FlyFrame == FlyFramesPerStop - 3)
	{
		FScreenshotRequest::RequestScreenshot(FlyDir / FString::Printf(TEXT("%04d_%s.png"), FlyIndex, *S.Label), false, false);
	}
	if (++FlyFrame >= FlyFramesPerStop)
	{
		auto Avg = [](const TArray<float>& V) { float T = 0.f; for (float F : V) { T += F; } return V.Num() ? T / V.Num() : 0.f; };
		auto Max = [](const TArray<float>& V) { float M = 0.f; for (float F : V) { M = FMath::Max(M, F); } return M; };
		FlyCsv += FString::Printf(TEXT("%d,%s,%.0f,%.0f,%.0f,%.1f,%.2f,%.1f,%.2f,%.2f,%.2f,%.1f\n"), FlyIndex, *S.Label, S.Loc.X, S.Loc.Y, S.Loc.Z,
			FlyFirstFrameMs, Avg(FlyFrameMs), Max(FlyFrameMs), Avg(FlyGameMs), Avg(FlyRenderMs), Avg(FlyGpuMs), Max(FlyGpuMs));
		if (FlyIndex % 20 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("FNFlyTour: %d/%d"), FlyIndex, FlyStops.Num());
			FFileHelper::SaveStringToFile(FlyCsv, *(FlyDir / TEXT("tour.csv")));
		}
		++FlyIndex;
		FlyFrame = 0;
	}
}

// ---------------------------------------------------------------------------------------------
// Stair test (test): walk the pawn up every interior flight of the generated Sildholmen buildings.
// The flights follow island2.py hall(): lanes at X0+1.1 / X0+2.5, start at Y0+1.5, 0.2 m rise and 0.3 m tread per step.

void AFNBRPlayerController::FNStairTest(int32 YSign, int32 OnePerVariant, int32 StartIndex)
{
	StairRuns.Reset();
	TSet<FString> Seen;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		const FFNBuildingVariant* V = FNBuildings::Find(*It);
		if (!V || (OnePerVariant && Seen.Contains(Mesh->GetName())))
		{
			continue;
		}
		Seen.Add(Mesh->GetName());
		const FTransform T = It->GetActorTransform();
		const float X0 = -V->W / 2.f, Y0 = -V->D / 2.f;
		const int32 N = FMath::RoundToInt(V->FH / 0.2f);
		const float Run = N * 0.3f;
		for (int32 K = 0; K < V->Floors; ++K)
		{
			const float Lane = (K % 2 == 0) ? X0 + 1.1f : X0 + 2.5f;
			const float YStart = (K % 2 == 0) ? Y0 + 1.5f : Y0 + 1.5f + Run;
			const float Dir = (K % 2 == 0) ? 1.f : -1.f;
			auto P = [&](float GX, float GY, float GZ) { return T.TransformPosition(FVector(GX * 100.f, YSign * GY * 100.f, GZ * 100.f)); };
			FStairRun R;
			R.Label = FString::Printf(TEXT("%s/%s flight %d"), *Mesh->GetName(), *It->GetName(), K);
			R.Start = P(Lane, YStart - Dir * 0.8f, K * V->FH + 0.05f);
			R.End = P(Lane, YStart + Dir * (Run + 0.6f), (K + 1) * V->FH);
			R.TargetZ = R.End.Z;
			StairRuns.Add(R);
		}
	}
	StairIndex = FMath::Clamp(StartIndex, 0, FMath::Max(StairRuns.Num() - 1, 0));
	StairTime = 0.f;
	StairLog = FString::Printf(TEXT("StairTest ysign=%d runs=%d from=%d\n"), YSign, StairRuns.Num(), StairIndex);
	UE_LOG(LogTemp, Display, TEXT("FNStairTest: %d flights"), StairRuns.Num());
}

void AFNBRPlayerController::TickStairTest(float DeltaTime)
{
	APawn* P = GetPawn();
	if (!P || !StairRuns.IsValidIndex(StairIndex))
	{
		if (StairRuns.Num() > 0)
		{
			FFileHelper::SaveStringToFile(StairLog, *(FPaths::ProjectSavedDir() / TEXT("StairTest.txt")), FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
			UE_LOG(LogTemp, Display, TEXT("FNStairTest: done -> %s"), *(FPaths::ProjectSavedDir() / TEXT("StairTest.txt")));
		}
		StairIndex = INDEX_NONE;
		return;
	}
	FStairRun& R = StairRuns[StairIndex];
	if (StairTime == 0.f)
	{
		const float Half = P->GetSimpleCollisionHalfHeight();
		P->SetActorLocation(R.Start + FVector(0, 0, Half + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		const FRotator Yaw(0.f, (R.End - R.Start).Rotation().Yaw, 0.f);
		SetControlRotation(Yaw);
		P->SetActorRotation(Yaw);
		R.MaxZ = -1e9f;
	}
	StairTime += DeltaTime;
	const FVector To = (R.End - P->GetActorLocation()).GetSafeNormal2D();
	if (StairTime > 0.3f)
	{
		P->AddMovementInput(To, 1.f);
	}
	const float FeetZ = P->GetActorLocation().Z - P->GetSimpleCollisionHalfHeight();
	R.MaxZ = FMath::Max(R.MaxZ, FeetZ);
	const bool bReached = FVector::Dist2D(P->GetActorLocation(), R.End) < 60.f && FMath::Abs(FeetZ - R.TargetZ) < 40.f;
	if (bReached || StairTime > 7.f)
	{
		StairLog += FString::Printf(TEXT("%s %s start=%s feet=%.0f target=%.0f maxfeet=%.0f dist2d=%.0f t=%.1f\n"),
			bReached ? TEXT("OK  ") : TEXT("FAIL"), *R.Label, *R.Start.ToString(), FeetZ, R.TargetZ, R.MaxZ,
			FVector::Dist2D(P->GetActorLocation(), R.End), StairTime);
		if (!bReached)
		{
			const ACharacter* Ch = Cast<ACharacter>(P);
			StairLog += FString::Printf(TEXT("     state: lobby=%d ignoreMove=%d mode=%d pawn=%s\n"), LobbyWidget ? 1 : 0, IsMoveInputIgnored() ? 1 : 0,
				Ch ? (int32)Ch->GetCharacterMovement()->MovementMode.GetValue() : -1, *P->GetName());
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("StairFail") / FString::Printf(TEXT("%03d.png"), StairIndex), false, false);
		}
		++StairIndex;
		StairTime = 0.f;
	}
}

void AFNBRPlayerController::FNDebugMove(float Forward, float Right, int32 bSprint)
{
	DebugMoveInput = FVector2D(Forward, Right);
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSprint(bSprint != 0);
	}
}

void AFNBRPlayerController::FNDebugShoot()
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugFireAt(Me->GetActorLocation() + GetControlRotation().Vector() * 3000.f);
	}
}

void AFNBRPlayerController::FNDebugReload()
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugReload();
	}
}

void AFNBRPlayerController::FNDebugTeleport(float X, float Y, float Yaw)
{
	APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FNDebugTeleport), false, P);
	const FVector Top(X, Y, 20000.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Top, Top - FVector(0, 0, 40000.f), ECC_Visibility, Q))
	{
		P->SetActorLocation(Hit.ImpactPoint + FVector(0, 0, P->GetSimpleCollisionHalfHeight() + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetControlRotation(FRotator(0.f, Yaw, 0.f));
		P->SetActorRotation(FRotator(0.f, Yaw, 0.f));
	}
}

void AFNBRPlayerController::FNHipTilt(float Pitch, float Yaw, float Roll)
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSetHipTilt(FRotator(Pitch, Yaw, Roll));
	}
}

void AFNBRPlayerController::FNDebugSkin(int32 Index)
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugSetSkin(Index);
	}
}

void AFNBRPlayerController::FNDebugGoChest(int32 Nth)
{
	APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	TArray<AFNLootChest*> Chests;
	for (TActorIterator<AFNLootChest> It(GetWorld()); It; ++It)
	{
		if (!It->bOpened)
		{
			Chests.Add(*It);
		}
	}
	const FVector Me = P->GetActorLocation();
	Chests.Sort([&](const AFNLootChest& A, const AFNLootChest& B) { return FVector::DistSquared(A.GetActorLocation(), Me) < FVector::DistSquared(B.GetActorLocation(), Me); });
	if (!Chests.IsValidIndex(Nth))
	{
		UE_LOG(LogTemp, Display, TEXT("FNDebugGoChest: only %d closed chests"), Chests.Num());
		return;
	}
	AFNLootChest* C = Chests[Nth];
	// The open side is the chest's +Y (right vector).
	const FVector Stand = C->GetActorLocation() + C->GetActorRightVector() * 170.f + FVector(0, 0, P->GetSimpleCollisionHalfHeight() + 5.f);
	P->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
	const FRotator Face = (C->GetActorLocation() - Stand).Rotation();
	SetControlRotation(FRotator(-20.f, Face.Yaw, 0.f));
	UE_LOG(LogTemp, Display, TEXT("FNDebugGoChest: %d closed chests, at %s"), Chests.Num(), *C->GetActorLocation().ToString());
}

void AFNBRPlayerController::FNDebugInteract()
{
	if (AFNCharacter* Me = Cast<AFNCharacter>(GetPawn()))
	{
		Me->DebugInteract();
	}
}

// ---------------------------------------------------------------- Lobby screen

void AFNBRPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->SetPlayerReady(GetPlayerState<AFNPlayerState>(), bReady);
	}
}

void AFNBRPlayerController::ServerSetPostMatchChoice_Implementation(uint8 Choice)
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->SetPostMatchChoice(GetPlayerState<AFNPlayerState>(), Choice);
	}
}

void AFNBRPlayerController::ServerSetSkin_Implementation(int32 Index)
{
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->SetPlayerSkin(this, Index);
	}
}

bool AFNBRPlayerController::IsMatchHost() const
{
	return HasAuthority() && IsLocalController() && GetNetMode() != NM_Client;
}

bool AFNBRPlayerController::ShouldShowLobby() const
{
	if (!IsLocalController() || MainMenu || bLobbyWarmup || FlyIndex != INDEX_NONE || StairIndex != INDEX_NONE
		|| FParse::Param(FCommandLine::Get(), TEXT("NoLobby")) || FParse::Param(FCommandLine::Get(), TEXT("FNAutoTest")))
	{
		return false;
	}
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const AFNCharacter* Char = Cast<AFNCharacter>(GetPawn());
	return GS && Char && !Char->IsDead() && (GS->Phase == EFNMatchPhase::WaitingForPlayers || GS->Phase == EFNMatchPhase::Countdown);
}

void AFNBRPlayerController::ApplyLobbyInputMode()
{
	if (!LobbyWidget)
	{
		return;
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(LobbyWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
}

void AFNBRPlayerController::SetLobbyOpen(bool bOpen)
{
	// Already in that state (e.g. WARM UP pressed when the screen was never opened): closing would dereference null.
	if (bOpen == (LobbyWidget != nullptr))
	{
		return;
	}
	AFNHUD* H = Cast<AFNHUD>(GetHUD());
	if (bOpen)
	{
		LobbyWidget = CreateWidget<UFNLobbyWidget>(this, UFNLobbyWidget::StaticClass());
		if (!LobbyWidget)
		{
			return;
		}
		LobbyWidget->AddToViewport(30);
		if (H && H->GetHudWidget())
		{
			H->GetHudWidget()->SetVisibility(ESlateVisibility::Collapsed);
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		LobbyCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, P);
		if (LobbyCamera)
		{
			LobbyCamera->GetCameraComponent()->SetFieldOfView(55.f);
			LobbyCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		// Turn the character towards the most open direction so the camera in front of it is not inside a wall.
		if (APawn* MyPawn = GetPawn())
		{
			const FVector Head = MyPawn->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			float BestFree = -1.f;
			float BestYaw = GetControlRotation().Yaw;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(FNLobbyCam), false, MyPawn);
			for (int32 i = 0; i < 12; ++i)
			{
				const float Yaw = GetControlRotation().Yaw + i * 30.f;
				const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
				FHitResult Hit;
				const float Free = GetWorld()->LineTraceSingleByChannel(Hit, Head, Head + Dir * 600.f, ECC_Camera, Q) ? Hit.Distance : 600.f;
				if (Free > BestFree + 1.f)
				{
					BestFree = Free;
					BestYaw = Yaw;
				}
			}
			SetControlRotation(FRotator(-5.f, BestYaw, 0.f));
		}
		UpdateLobbyCamera(0.f, true);
		if (LobbyCamera)
		{
			SetViewTargetWithBlend(LobbyCamera, 0.6f, VTBlend_EaseInOut, 2.f);
		}
		ApplyLobbyInputMode();
		// The skin picked last time (stored locally) goes to the server once per session.
		if (!bSentSkinPreference)
		{
			bSentSkinPreference = true;
			const UFNGameUserSettings* S = UFNGameUserSettings::Get();
			if (S && S->PreferredSkin >= 0 && S->PreferredSkin < AFNCharacter::NumSkinChoices)
			{
				ServerSetSkin(S->PreferredSkin);
			}
		}
	}
	else
	{
		LobbyWidget->RemoveFromParent();
		LobbyWidget = nullptr;
		if (LobbyCamera)
		{
			LobbyCamera->Destroy();
			LobbyCamera = nullptr;
		}
		if (H && H->GetHudWidget())
		{
			H->GetHudWidget()->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		if (APawn* MyPawn = GetPawn())
		{
			SetViewTargetWithBlend(MyPawn, 0.4f, VTBlend_EaseInOut, 2.f);
		}
		if (!PauseMenu)
		{
			RestoreGameInput();
		}
	}
}

void AFNBRPlayerController::UpdateLobbyCamera(float DeltaTime, bool bSnap)
{
	const APawn* MyPawn = GetPawn();
	if (!LobbyCamera || !MyPawn)
	{
		return;
	}
	// In front of the character, a little to its right, so it stands right of centre with the UI on the left (Fortnite-style).
	const FVector Fwd = FRotator(0.f, MyPawn->GetActorRotation().Yaw, 0.f).Vector();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	const FVector Chest = MyPawn->GetActorLocation() + FVector(0.f, 0.f, 25.f);
	FVector Desired = Chest + Fwd * 330.f + Right * 95.f + FVector(0.f, 0.f, 15.f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FNLobbyCam), false, MyPawn);
	if (GetWorld()->SweepSingleByChannel(Hit, Chest, Desired, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Q))
	{
		Desired = Hit.Location;
	}
	const FRotator Rot = (-Fwd).Rotation() + FRotator(-3.f, 0.f, 0.f);
	const FVector Loc = bSnap ? Desired : FMath::VInterpTo(LobbyCamera->GetActorLocation(), Desired, DeltaTime, 6.f);
	LobbyCamera->SetActorLocationAndRotation(Loc, Rot);
}

void AFNBRPlayerController::LobbyWarmUp()
{
	bLobbyWarmup = true;
	SetLobbyOpen(false);
}

void AFNBRPlayerController::OpenLobbyScreen()
{
	bLobbyWarmup = false;
	if (PauseMenu)
	{
		SetPauseMenuOpen(false);
	}
}

void AFNBRPlayerController::LobbyCycleSkin(int32 Dir)
{
	const AFNPlayerState* PS = GetPlayerState<AFNPlayerState>();
	const AFNCharacter* Char = Cast<AFNCharacter>(GetPawn());
	const int32 N = AFNCharacter::NumSkinChoices;
	const int32 Current = PS && PS->PreferredSkin >= 0 ? PS->PreferredSkin : (Char ? Char->SkinIndex : 0);
	const int32 Next = ((Current + Dir) % N + N) % N;
	ServerSetSkin(Next);
	if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
	{
		S->PreferredSkin = Next;
		S->SaveSettings();
	}
}

bool AFNBRPlayerController::LobbyInviteFriends(FString& OutReason)
{
	IOnlineSubsystem* OSS = Online::GetSubsystem(GetWorld());
	if (!OSS || OSS->GetSubsystemName() != STEAM_SUBSYSTEM)
	{
		OutReason = FNLoc(TEXT("Steam is not running. Friends can join with Join by IP."), TEXT("Steam kjører ikke. Venner kan bli med via Join by IP."));
		return false;
	}
	const IOnlineSessionPtr Sessions = OSS->GetSessionInterface();
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		OutReason = FNLoc(TEXT("This match is not a Steam match. Host with Steam from the main menu to invite friends."),
			TEXT("Dette er ikke en Steam-kamp. Host med Steam fra hovedmenyen for å invitere venner."));
		return false;
	}
	const IOnlineExternalUIPtr UI = OSS->GetExternalUIInterface();
	if (!UI.IsValid() || !UI->ShowInviteUI(0, NAME_GameSession))
	{
		OutReason = FNLoc(TEXT("Could not open the Steam overlay (Shift+Tab)."), TEXT("Klarte ikke å åpne Steam-overlayet (Shift+Tab)."));
		return false;
	}
	return true;
}

// ---------------------------------------------------------------- Radio (The Last Transmission)

void AFNBRPlayerController::OpenRadioPanel(AFNRadioTransmitter* Transmitter)
{
	if (!IsLocalController() || !Transmitter || RadioWidget || MainMenu || PauseMenu || LobbyWidget)
	{
		return;
	}
	RadioWidget = CreateWidget<UFNRadioWidget>(this, UFNRadioWidget::StaticClass());
	if (!RadioWidget)
	{
		return;
	}
	RadioTransmitter = Transmitter;
	RadioOpenedTime = GetWorld()->GetTimeSeconds();
	LastRadioResult = 255;
	RadioWidget->AddToViewport(35);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(RadioWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	SetIgnoreLookInput(true);
	FNAudio::RadioPanel(GetWorld(), true);
}

void AFNBRPlayerController::CloseRadioPanel()
{
	if (!RadioWidget)
	{
		return;
	}
	RadioWidget->RemoveFromParent();
	RadioWidget = nullptr;
	RadioTransmitter = nullptr;
	FNAudio::RadioPanel(GetWorld(), false);
	RestoreGameInput();
}

void AFNBRPlayerController::UpdateRadioPanel()
{
	if (!RadioWidget)
	{
		return;
	}
	// The panel holds the mouse and the player stands still: it must never trap them in a fight or a phase change.
	const AFNCharacter* Me = Cast<AFNCharacter>(GetPawn());
	const AFNRadioTransmitter* T = RadioTransmitter.Get();
	const bool bHit = LastDamageTime > RadioOpenedTime;
	const bool bAway = !Me || !T || FVector::Dist(Me->GetActorLocation(), T->GetInteractLocation()) > GetDefault<AFNRadioTransmitter>()->UseRange + 100.f;
	if (!Me || Me->IsDead() || bHit || bAway || LobbyWidget || MainMenu)
	{
		CloseRadioPanel();
	}
}

void AFNBRPlayerController::RequestRadioTransmit(int32 MessageId, int32 PlaceId)
{
	if (!FNRadio::IsValidPair(MessageId, PlaceId))
	{
		return;
	}
	ServerRadioTransmit(RadioTransmitter.Get(), static_cast<uint8>(MessageId), static_cast<uint8>(PlaceId));
}

void AFNBRPlayerController::ServerRadioTransmit_Implementation(AFNRadioTransmitter* Transmitter, uint8 MessageId, uint8 PlaceId)
{
	float Retry = 0.f;
	const EFNRadioResult R = FNRadio::PlayerTransmit(this, Transmitter, MessageId, PlaceId, Retry);
	ClientRadioResult(static_cast<uint8>(R), Retry);
}

void AFNBRPlayerController::ClientRadioResult_Implementation(uint8 Result, float RetryServerTime)
{
	LastRadioResult = Result;
	LastRadioResultTime = GetWorld()->GetTimeSeconds();
	LastRadioRetryServerTime = RetryServerTime;
	UE_LOG(LogTemp, Display, TEXT("FNRadio result: %d (%s)"), Result, *FNRadio::ResultText(static_cast<EFNRadioResult>(FMath::Min<uint8>(Result, static_cast<uint8>(EFNRadioResult::Count)))));
	if (RadioWidget)
	{
		RadioWidget->OnServerResult(static_cast<EFNRadioResult>(FMath::Min<uint8>(Result, static_cast<uint8>(EFNRadioResult::Count))));
	}
}

void AFNBRPlayerController::FNRadioSend(int32 Anchor, int32 MessageId, int32 PlaceId, int32 bTeleport)
{
	AFNRadioTransmitter* Target = nullptr;
	for (TActorIterator<AFNRadioTransmitter> It(GetWorld()); It; ++It)
	{
		if (It->AnchorIndex == Anchor)
		{
			Target = *It;
		}
	}
	if (!Target)
	{
		UE_LOG(LogTemp, Display, TEXT("FNRadioSend: no transmitter %d"), Anchor);
		return;
	}
	if (bTeleport)
	{
		ServerDebugGoRadio(Anchor);
	}
	// Straight to the server with whatever ids were given, so bad ids test the server's checks too.
	UE_LOG(LogTemp, Display, TEXT("FNRadioSend: %s -> transmitter %d msg %d place %d"), *GetName(), Anchor, MessageId, PlaceId);
	ServerRadioTransmit(Target, static_cast<uint8>(FMath::Clamp(MessageId, 0, 255)), static_cast<uint8>(FMath::Clamp(PlaceId, 0, 255)));
}

void AFNBRPlayerController::FNDebugGoRadio(int32 Index)
{
	ServerDebugGoRadio(Index);
}

void AFNBRPlayerController::ServerDebugGoRadio_Implementation(int32 Index)
{
#if !UE_BUILD_SHIPPING
	APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	for (TActorIterator<AFNRadioTransmitter> It(GetWorld()); It; ++It)
	{
		if (It->AnchorIndex != Index)
		{
			continue;
		}
		const FVector Front = It->GetActorLocation() + It->GetActorForwardVector() * 160.f + FVector(0, 0, P->GetSimpleCollisionHalfHeight() + 10.f);
		P->SetActorLocation(Front, false, nullptr, ETeleportType::TeleportPhysics);
		const FRotator Face = (It->GetInteractLocation() - Front).Rotation();
		SetControlRotation(FRotator(-10.f, Face.Yaw, 0.f));
		ClientSetRotation(GetControlRotation());
		UE_LOG(LogTemp, Display, TEXT("FNDebugGoRadio: %s at transmitter %d"), *GetName(), Index);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("FNDebugGoRadio: no transmitter %d"), Index);
#endif
}

void AFNBRPlayerController::FNRadioDump()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const AFNPlayerState* PS = GetPlayerState<AFNPlayerState>();
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : 0.f;
	UE_LOG(LogTemp, Display, TEXT("FNRadioDump %s: uses %d, next %.1f (now %.1f), log %d"), *GetName(),
		PS ? PS->RadioUses : -1, PS ? PS->RadioNextServerTime : -1.f, Now, GS ? GS->RadioLog.Num() : -1);
	if (GS)
	{
		for (const FFNRadioEntry& E : GS->RadioLog)
		{
			UE_LOG(LogTemp, Display, TEXT("FNRadioDump   [%u/%u via %u] %s  trace %s r=%.0f"), E.MessageId, E.PlaceId, E.AnchorIndex,
				*FNRadio::FormatMessage(E.MessageId, E.PlaceId), *E.TraceCenter.ToCompactString(), E.TraceRadius);
		}
	}
	for (TActorIterator<AFNRadioTransmitter> It(GetWorld()); It; ++It)
	{
		UE_LOG(LogTemp, Display, TEXT("FNRadioDump   transmitter %u at %s ready %s"), It->AnchorIndex, *It->GetActorLocation().ToCompactString(), It->IsReady(Now) ? TEXT("yes") : TEXT("no"));
	}
}

void AFNBRPlayerController::FNRadioShots()
{
#if !UE_BUILD_SHIPPING
	RadioShotStep = 0;
	GetWorldTimerManager().SetTimer(RadioShotTimer, this, &AFNBRPlayerController::RadioShotTick, 2.5f, true, 4.f);
#endif
}

void AFNBRPlayerController::RadioShot(const FString& Name)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("RadioShots") / (Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogTemp, Display, TEXT("FNRadioShots: %s"), *Path);
}

void AFNBRPlayerController::RadioShotTick()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const int32 S = RadioShotStep++;
	auto Lang = [](int32 L) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("fn.Language"))) V->Set(L); };
	if (S == 0)
	{
		Lang(0);
		FNStart();
		return;
	}
	if (!GS || GS->Phase != EFNMatchPhase::InProgress)
	{
		if (S > 20)
		{
			UE_LOG(LogTemp, Warning, TEXT("FNRadioShots: match did not start"));
			GetWorldTimerManager().ClearTimer(RadioShotTimer);
		}
		return;
	}
	// Steps relative to the match start.
	static int32 Base = -1;
	if (Base < 0) { Base = S; }
	const int32 K = S - Base;
	AFNRadioTransmitter* T0 = nullptr;
	for (TActorIterator<AFNRadioTransmitter> It(GetWorld()); It; ++It) { if (It->AnchorIndex == 0) T0 = *It; }
	if (K >= 0 && K < 10)
	{
		// Two steps per transmitter: go there, then shoot it (the prompt needs a focus update first).
		const int32 Idx = K / 2;
		if (K % 2 == 0) { FNDebugGoRadio(Idx); }
		else { RadioShot(FString::Printf(TEXT("world_%d"), Idx)); }
		return;
	}
	switch (K)
	{
	case 10: FNDebugGoRadio(0); break;
	case 11: if (T0) OpenRadioPanel(T0); break;
	case 12: RadioShot(TEXT("panel_en")); break;
	case 13: if (RadioWidget) RequestRadioTransmit(2, 1); break;
	case 14: RadioShot(TEXT("banner_en")); break;
	case 15: bBigMapOpen = true; break;
	case 16: RadioShot(TEXT("map_en")); break;
	case 17: bBigMapOpen = false; Lang(1); if (T0) OpenRadioPanel(T0); break;
	case 18: RadioShot(TEXT("panel_no")); break;
	case 19: if (RadioWidget) RequestRadioTransmit(0, 2); break;   // refused: player cooldown
	case 20: RadioShot(TEXT("panel_no_refused")); break;
	case 21: CloseRadioPanel(); break;
	case 22:
		// Step back 25 m and look at the transmitter: is it findable (beacon, silhouette)?
		if (APawn* P = GetPawn(); P && T0)
		{
			const FVector Back = T0->GetActorLocation() + T0->GetActorForwardVector() * 2500.f + FVector(0, 0, 300.f);
			P->SetActorLocation(Back, false, nullptr, ETeleportType::TeleportPhysics);
			SetControlRotation(FRotator(-6.f, (T0->GetActorLocation() - Back).Rotation().Yaw, 0.f));
		}
		break;
	case 23: RadioShot(TEXT("world_far")); break;
	case 24:
		// Close-up of the radio face from a free camera (no player in the way).
		if (T0)
		{
			if (!FlyCamera) { FlyCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity); }
			const FVector Eye = T0->GetActorLocation() + T0->GetActorForwardVector() * 230.f + T0->GetActorRightVector() * 90.f + FVector(0, 0, 165.f);
			FlyCamera->SetActorLocationAndRotation(Eye, (T0->GetActorLocation() + FVector(0, 0, 120.f) - Eye).Rotation());
			SetViewTarget(FlyCamera);
		}
		break;
	case 25: RadioShot(TEXT("closeup")); break;
	case 26: Lang(0); UE_LOG(LogTemp, Display, TEXT("FNRadioShots: DONE")); GetWorldTimerManager().ClearTimer(RadioShotTimer); break;
	default: break;
	}
}

void AFNBRPlayerController::FNAuditShots(int32 Tour)
{
#if !UE_BUILD_SHIPPING
	AuditTour = Tour;
	AuditStep = 0;
	GetWorldTimerManager().SetTimer(AuditTimer, this, &AFNBRPlayerController::AuditTick, 2.5f, true, 5.f);
#endif
}

void AFNBRPlayerController::AuditTick()
{
	auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("AuditShots") / (FString(Name) + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("FNAuditShots: %s"), *Path);
	};
	const int32 S = AuditStep++;
	auto Done = [this]() { UE_LOG(LogTemp, Display, TEXT("FNAuditShots: DONE")); GetWorldTimerManager().ClearTimer(AuditTimer); };
	if (AuditTour == 0)
	{
		switch (S)
		{
		case 0: Shot(TEXT("menu_main")); break;
		case 1: if (MainMenu) MainMenu->OpenDebugPage(1); break;
		case 2: Shot(TEXT("menu_play")); break;
		case 3: if (MainMenu) MainMenu->OpenDebugPage(3); break;
		case 4: Shot(TEXT("menu_settings")); break;
		default: Done(); break;
		}
		return;
	}
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	switch (S)
	{
	case 0: Shot(TEXT("lobby")); break;
	case 1: LobbyWarmUp(); break;
	case 2: Shot(TEXT("warmup")); break;
	case 3: FNStart(); break;
	case 5: Shot(TEXT("countdown")); break;
	case 8: FNDebugGive(TEXT("Rifle")); break;
	case 9: Shot(TEXT("hud_rifle")); break;
	case 10: FNDebugPose(1, 0); break;
	case 11: Shot(TEXT("hud_aim")); break;
	case 12: FNDebugPose(0, 0); FNDebugShoot(); break;
	case 13: Shot(TEXT("hud_after_shot")); break;
	case 14: SetPauseMenuOpen(true); break;
	case 15: Shot(TEXT("pause")); break;
	case 16: SetPauseMenuOpen(false); bBigMapOpen = true; break;
	case 17: Shot(TEXT("bigmap")); break;
	case 18: bBigMapOpen = false; FNEnd(); break;
	case 20: Shot(TEXT("endscreen")); break;
	case 22: Shot(TEXT("endscreen_2")); Done(); break;
	default: break;
	}
	(void)GS;
}

void AFNBRPlayerController::FNMapShots()
{
#if !UE_BUILD_SHIPPING
	MapStops.Reset();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FNMapShots), false);
	auto GroundZ = [&](const FVector2D& P, float Fallback)
	{
		FHitResult Hit;
		const FVector Top(P.X, P.Y, 20000.f);
		return GetWorld()->LineTraceSingleByChannel(Hit, Top, Top - FVector(0, 0, 30000.f), ECC_Visibility, Q) ? Hit.ImpactPoint.Z : Fallback;
	};
	for (int32 i = 0; i < FNRadio::NumPlaces(); ++i)
	{
		const FNRadio::FPlaceDef* P = FNRadio::GetPlace(i);
		if (!P || P->Kind != FNRadio::EPlaceKind::Poi)
		{
			continue;
		}
		const float CZ = GroundZ(P->Center, 0.f);
		const FVector Center(P->Center.X, P->Center.Y, CZ + 200.f);
		for (int32 k = 0; k < 3; ++k)
		{
			const float A = FMath::DegreesToRadians(30.f + k * 120.f);
			const FVector2D At = P->Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * (P->Radius * 0.55f);
			const FVector Eye(At.X, At.Y, GroundZ(At, CZ) + 170.f);
			MapStops.Add({ Eye, (Center - Eye).Rotation(), FString::Printf(TEXT("%s_eye%d"), P->ShortEn, k).Replace(TEXT(" "), TEXT("_")) });
		}
		const FVector Air = Center + FVector(-P->Radius * 0.9f, -P->Radius * 0.4f, P->Radius * 0.7f);
		MapStops.Add({ Air, (Center - Air).Rotation(), FString::Printf(TEXT("%s_air"), P->ShortEn).Replace(TEXT(" "), TEXT("_")) });
	}
	// Inside three different houses, looking at the stairs (ground floor and the top floor).
	{
		int32 i = 0;
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It && i < 60; ++It)
		{
			const FFNBuildingVariant* V = FNBuildings::Find(*It);
			if (!V || (i++ % 20) != 0)
			{
				continue;
			}
			const float X0 = -V->W / 2.f, Y0 = -V->D / 2.f;
			for (int32 Fl : { 0, V->Floors - 1 })
			{
				const float Z = Fl * V->FH;
				const FVector Eye = FNBuildings::ToWorld(*It, X0 + 4.6f, Y0 + 0.9f, Z + 1.7f);
				const FVector At = FNBuildings::ToWorld(*It, X0 + 1.8f, Y0 + 3.6f, Z + 1.6f);
				MapStops.Add({ Eye, (At - Eye).Rotation(), FString::Printf(TEXT("house%d_floor%d"), i, Fl) });
			}
		}
	}
	MapStops.Add({ FVector(-52000.f, 0.f, 16000.f), FRotator(-18.f, 0.f, 0.f), TEXT("island_south") });
	MapStops.Add({ FVector(0.f, 52000.f, 16000.f), FRotator(-18.f, -90.f, 0.f), TEXT("island_east") });
	if (!FlyCamera)
	{
		FlyCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
	}
	if (AFNHUD* H = Cast<AFNHUD>(GetHUD()); H && H->GetHudWidget())
	{
		H->GetHudWidget()->SetVisibility(ESlateVisibility::Collapsed);
	}
	MapStep = 0;
	GetWorldTimerManager().SetTimer(MapTimer, this, &AFNBRPlayerController::MapShotTick, 1.5f, true, 4.f);
#endif
}

void AFNBRPlayerController::MapShotTick()
{
	// Even steps move the camera, odd steps take the shot (streaming and auto exposure get a moment).
	const int32 S = MapStep++;
	const int32 I = S / 2;
	if (!MapStops.IsValidIndex(I) || !FlyCamera)
	{
		UE_LOG(LogTemp, Display, TEXT("FNMapShots: DONE (%d)"), MapStops.Num());
		GetWorldTimerManager().ClearTimer(MapTimer);
		return;
	}
	if (S % 2 == 0)
	{
		FlyCamera->SetActorLocationAndRotation(MapStops[I].Loc, MapStops[I].Rot);
		SetViewTarget(FlyCamera);
		return;
	}
	FString Sub;
	FParse::Value(FCommandLine::Get(), TEXT("FNMapShotsDir="), Sub);
	const FString Path = FPaths::ProjectSavedDir() / TEXT("MapShots") / Sub / (MapStops[I].Label + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, false, false);
	// Frame rate over the 1.5 s since the camera moved here.
	static uint64 LastFrames = 0;
	static double LastTime = 0.0;
	const double NowT = FPlatformTime::Seconds();
	const double Fps = LastTime > 0.0 ? double(GFrameCounter - LastFrames) / (NowT - LastTime) : 0.0;
	LastFrames = GFrameCounter;
	LastTime = NowT;
	UE_LOG(LogTemp, Display, TEXT("FNMapShots: %s  fps %.0f"), *Path, Fps);
}

void AFNBRPlayerController::FNLook(float Sky, float Fog, float Sun, float ExposureBias, int32 bLumen, float SunPitch, float SunKelvin)
{
#if !UE_BUILD_SHIPPING
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		if (Sky >= 0.f) { It->GetLightComponent()->SetIntensity(Sky); It->GetLightComponent()->RecaptureSky(); }
		UE_LOG(LogTemp, Display, TEXT("FNLook: sky %.2f"), It->GetLightComponent()->Intensity);
	}
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		if (Fog >= 0.f) { It->GetComponent()->SetFogDensity(Fog); }
		UE_LOG(LogTemp, Display, TEXT("FNLook: fog %.4f"), It->GetComponent()->FogDensity);
	}
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		if (Sun >= 0.f) { It->GetLightComponent()->SetIntensity(Sun); }
		if (SunPitch < 0.f)
		{
			FRotator R = It->GetActorRotation();
			R.Pitch = SunPitch;
			It->SetActorRotation(R);
		}
		if (SunKelvin > 0.f)
		{
			It->GetLightComponent()->SetLightColor(FLinearColor::White);
			It->GetLightComponent()->bUseTemperature = true;
			It->GetLightComponent()->SetTemperature(SunKelvin);
		}
		UE_LOG(LogTemp, Display, TEXT("FNLook: sun %.2f"), It->GetLightComponent()->Intensity);
	}
	for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
	{
		FPostProcessSettings& PP = It->Settings;
		if (ExposureBias > -50.f)
		{
			PP.bOverride_AutoExposureBias = true;
			PP.AutoExposureBias = ExposureBias;
		}
		PP.bOverride_DynamicGlobalIlluminationMethod = true;
		PP.DynamicGlobalIlluminationMethod = bLumen ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
		UE_LOG(LogTemp, Display, TEXT("FNLook: pp exposure %.2f gi %d unbound %d"), PP.AutoExposureBias, (int32)PP.DynamicGlobalIlluminationMethod, It->bUnbound ? 1 : 0);
	}
#endif
}

void AFNBRPlayerController::FNHouseCam(int32 Nth, int32 Floor)
{
#if !UE_BUILD_SHIPPING
	int32 i = 0;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const FFNBuildingVariant* V = FNBuildings::Find(*It);
		if (!V || i++ != Nth)
		{
			continue;
		}
		const float X0 = -V->W / 2.f, Y0 = -V->D / 2.f;
		const float Z = Floor * V->FH;
		const FVector Eye = FNBuildings::ToWorld(*It, X0 + 4.6f, Y0 + 0.9f, Z + 1.7f);
		const FVector At = FNBuildings::ToWorld(*It, X0 + 1.8f, Y0 + 3.6f, Z + 1.6f);
		if (!FlyCamera) { FlyCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity); }
		FlyCamera->SetActorLocationAndRotation(Eye, (At - Eye).Rotation());
		SetViewTarget(FlyCamera);
		UE_LOG(LogTemp, Display, TEXT("FNHouseCam: %s floor %d"), *It->GetName(), Floor);
		return;
	}
#endif
}

void AFNBRPlayerController::FNShot(const FString& Name)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("MapShots") / (Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, false, false);
	UE_LOG(LogTemp, Display, TEXT("FNShot: %s"), *Path);
}

void AFNBRPlayerController::FNDropShots()
{
#if !UE_BUILD_SHIPPING
	DropStep = 0;
	GetWorldTimerManager().SetTimer(DropTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const int32 S = DropStep++;
		const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
		if (S == 0) { FNStart(); return; }
		if (!GS || GS->Phase != EFNMatchPhase::InProgress) { if (S > 20) GetWorldTimerManager().ClearTimer(DropTimer); return; }
		static int32 Shot = 0;
		FNShot(FString::Printf(TEXT("drop_%02d"), Shot++));
		// From shot 3 on, alternate a side view close to the player to check how the canopy hangs.
		if (APawn* Me = GetPawn(); Me && Shot >= 3)
		{
			if (!FlyCamera) { FlyCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity); }
			const FVector Eye = Me->GetActorLocation() + Me->GetActorRightVector() * 650.f + FVector(0, 0, 150.f) - Me->GetActorForwardVector() * 150.f;
			FlyCamera->SetActorLocationAndRotation(Eye, (Me->GetActorLocation() + FVector(0, 0, 200.f) - Eye).Rotation());
			if (Shot % 2) { SetViewTarget(FlyCamera); } else { SetViewTarget(Me); }
		}
		const AFNCharacter* C = Cast<AFNCharacter>(GetPawn());
		if (Shot > 14 || (C && !C->bDeploying && Shot > 3))
		{
			UE_LOG(LogTemp, Display, TEXT("FNDropShots: DONE"));
			GetWorldTimerManager().ClearTimer(DropTimer);
		}
	}), 2.f, true, 5.f);
#endif
}
