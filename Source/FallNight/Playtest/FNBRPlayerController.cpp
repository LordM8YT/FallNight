#include "FNBRPlayerController.h"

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
	SetPauseMenuOpen(!PauseMenu);
}

void AFNBRPlayerController::SetPauseMenuOpen(bool bOpen)
{
	if (MainMenu || bOpen == (PauseMenu != nullptr))
	{
		return;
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
	if (MainMenu)
	{
		UpdateMenuCamera(DeltaTime);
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
