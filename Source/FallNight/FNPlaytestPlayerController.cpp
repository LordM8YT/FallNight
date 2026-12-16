// Copyright Epic Games, Inc. All Rights Reserved.

#include "FNPlaytestPlayerController.h"

#include "FNPlaytestSessionSubsystem.h"
#include "FNPlaytestWidget.h"
#include "FNHUD.h"
#include "FNHudWidget.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "InputCoreTypes.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "FNVersion.h"
#include "FNFeedback.h"
#include "InputMappingContext.h"
#include "UObject/ConstructorHelpers.h"

AFNPlaytestPlayerController::AFNPlaytestPlayerController()
{
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> DefaultMappingContext(
		TEXT("/Game/UE_Maler/Input/IMC_Default.IMC_Default"));
	if (DefaultMappingContext.Succeeded())
	{
		DefaultMappingContexts.Add(DefaultMappingContext.Object);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Could not find /Game/UE_Maler/Input/IMC_Default."));
	}

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MouseLookMappingContext(
		TEXT("/Game/UE_Maler/Input/IMC_MouseLook.IMC_MouseLook"));
	if (MouseLookMappingContext.Succeeded())
	{
		DefaultMappingContexts.Add(MouseLookMappingContext.Object);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Could not find /Game/UE_Maler/Input/IMC_MouseLook."));
	}
}

void AFNPlaytestPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ThisClass::TogglePlaytestPanel);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Playtest controller has no input component."));
	}
}

void AFNPlaytestPlayerController::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Display, TEXT("Playtest controller BeginPlay: %s, local=%d, dedicated=%d."),
		*GetNameSafe(this), IsLocalController(), IsRunningDedicatedServer());

	if (!IsLocalController() || IsRunningDedicatedServer())
	{
		return;
	}

	PlaytestWidget = CreateWidget<UFNPlaytestWidget>(this, UFNPlaytestWidget::StaticClass());
	if (PlaytestWidget)
	{
		PlaytestWidget->AddToViewport(10);
		UE_LOG(LogTemp, Display, TEXT("Playtest panel widget added to viewport for %s."), *GetNameSafe(this));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Could not create the playtest widget for %s."), *GetNameSafe(this));
	}

#if !UE_BUILD_SHIPPING
	if (GetNetMode() == NM_Standalone && FParse::Param(FCommandLine::Get(), TEXT("PlaytestHost")))
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UFNPlaytestSessionSubsystem* Sessions = GameInstance->GetSubsystem<UFNPlaytestSessionSubsystem>())
			{
				UE_LOG(LogTemp, Display, TEXT("Starting playtest host from the -PlaytestHost command-line flag."));
				Sessions->HostPlaytestSession();
			}
		}
	}
	if (GetNetMode() == NM_Standalone && FParse::Param(FCommandLine::Get(), TEXT("PlaytestFind")))
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UFNPlaytestSessionSubsystem* Sessions = GameInstance->GetSubsystem<UFNPlaytestSessionSubsystem>())
			{
				UE_LOG(LogTemp, Display, TEXT("Searching for a playtest match from the -PlaytestFind command-line flag."));
				Sessions->FindAndJoinPlaytestSession();
			}
		}
	}
#endif
}

void AFNPlaytestPlayerController::TogglePlaytestPanel()
{
	if (PlaytestWidget)
	{
		UE_LOG(LogTemp, Display, TEXT("Toggling playtest panel for %s."), *GetNameSafe(this));
		PlaytestWidget->TogglePanel();
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot toggle playtest panel: widget is missing."));
	}
}

void AFNPlaytestPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// About one minute of history at 60-200 FPS.
	if (DeltaTime > 0.f)
	{
		const float Fps = 1.f / DeltaTime;
		AverageFps = AverageFps <= 0.f ? Fps : FMath::Lerp(AverageFps, Fps, FMath::Clamp(DeltaTime / 60.f, 0.f, 1.f));
	}
}

bool AFNPlaytestPlayerController::SubmitPlaytestFeedback(const FString& Feedback, const TArray<int32>& Answers)
{
	const double Now = FPlatformTime::Seconds();
	if (Now - LastLocalReportTime < 60.0)
	{
		ClientReportFeedbackStatus(FString::Printf(TEXT("Please wait %d s before sending another report."), FMath::CeilToInt(60.0 - (Now - LastLocalReportTime))));
		return false;
	}
	const FString Text = Feedback.TrimStartAndEnd().Left(1000);
	LastLocalReportTime = Now;

	TArray<TPair<FString, FString>> Fields;
	const TArray<FNFeedback::FQuestion>& Q = FNFeedback::Questions();
	for (int32 i = 0; i < Q.Num(); ++i)
	{
		const int32 A = Answers.IsValidIndex(i) ? Answers[i] : -1;
		Fields.Add({ Q[i].Label, A >= 0 && Q[i].Options.IsValidIndex(A) ? Q[i].Options[A] : FString(TEXT("-")) });
	}
	Fields.Append(FNFeedback::GatherContext(this, AverageFps));
	const APlayerState* PS = GetPlayerState<APlayerState>();
	const FString Name = PS ? PS->GetPlayerName().Left(40) : FString(TEXT("Player"));
	TWeakObjectPtr<AFNPlaytestPlayerController> WeakThis = this;
	const bool bStarted = FNFeedback::Send(FString::Printf(TEXT("F8 report from %s"), *Name), Text.IsEmpty() ? FString(TEXT("(no text)")) : Text, Fields, 0xF29A2E,
		[WeakThis](bool bOk)
		{
			if (WeakThis.IsValid())
			{
				WeakThis->ClientReportFeedbackStatus(bOk ? TEXT("Report sent to the FallNight team. Thanks!") : TEXT("Could not reach the team right now - the report is saved on your PC."));
			}
		});
	ClientReportFeedbackStatus(bStarted ? TEXT("Sending...") : TEXT("Report saved on your PC (Saved/PlaytestFeedback)."));

	// The host keeps a CSV too when we are connected.
	if (GetNetMode() == NM_Client || GetNetMode() == NM_ListenServer)
	{
		FString Meta;
		for (const TPair<FString, FString>& P : Fields) { Meta += FString::Printf(TEXT("%s=%s; "), *P.Key, *P.Value); }
		ServerSubmitPlaytestFeedback(Text.IsEmpty() ? FString(TEXT("(answers only)")) : Text, Meta);
	}
	return true;
}

void AFNPlaytestPlayerController::SetPlaytestPanelOpen(bool bIsOpen)
{
	if (!IsLocalController())
	{
		return;
	}

	SetShowMouseCursor(bIsOpen);
	if (bIsOpen)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		return;
	}
	// The match end screen may still be open; it needs the cursor to stay clickable.
	if (const AFNHUD* H = Cast<AFNHUD>(GetHUD()))
	{
		if (H->GetHudWidget() && H->GetHudWidget()->WantsCursor())
		{
			SetShowMouseCursor(true);
			FInputModeGameAndUI InputMode;
			InputMode.SetHideCursorDuringCapture(false);
			SetInputMode(InputMode);
			return;
		}
	}
	SetInputMode(FInputModeGameOnly());
}

void AFNPlaytestPlayerController::ServerSubmitPlaytestFeedback_Implementation(const FString& Feedback, const FString& Meta)
{
	const FString SafeMeta = Meta.Left(800);
	const FString TrimmedFeedback = Feedback.TrimStartAndEnd();
	if (TrimmedFeedback.IsEmpty() || TrimmedFeedback.Len() > 1000)
	{
		ClientReportFeedbackStatus(TEXT("The report must be 1-1000 characters."));
		return;
	}

	const float CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (CurrentTime - LastFeedbackSubmissionTime < 60.0f)
	{
		ClientReportFeedbackStatus(TEXT("Please wait a moment before sending another report."));
		return;
	}

	const FString FeedbackDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlaytestFeedback"));
	if (!IFileManager::Get().MakeDirectory(*FeedbackDirectory, true))
	{
		UE_LOG(LogTemp, Error, TEXT("Could not create playtest feedback directory: %s"), *FeedbackDirectory);
		ClientReportFeedbackStatus(TEXT("The host could not save the report."));
		return;
	}

	const FString FeedbackPath = FPaths::Combine(FeedbackDirectory, TEXT("feedback.csv"));
	const bool bNeedsHeader = !IFileManager::Get().FileExists(*FeedbackPath);
	const FString PlayerName = GetPlayerState<APlayerState>()
		? GetPlayerState<APlayerState>()->GetPlayerName()
		: TEXT("Unknown");
	auto EscapeCsvField = [](const FString& Value)
	{
		FString Escaped = Value.Replace(TEXT("\""), TEXT("\"\""));
		Escaped.ReplaceInline(TEXT("\r"), TEXT(" "));
		Escaped.ReplaceInline(TEXT("\n"), TEXT(" "));
		return FString::Printf(TEXT("\"%s\""), *Escaped);
	};

	FString CsvRow;
	if (bNeedsHeader)
	{
		CsvRow += TEXT("utc_timestamp,player_name,feedback,context\r\n");
	}
	CsvRow += FString::Printf(
		TEXT("%s,%s,%s,%s\r\n"),
		*EscapeCsvField(FDateTime::UtcNow().ToIso8601()),
		*EscapeCsvField(PlayerName),
		*EscapeCsvField(TrimmedFeedback),
		*EscapeCsvField(SafeMeta));

	if (!FFileHelper::SaveStringToFile(
		CsvRow,
		*FeedbackPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(),
		FILEWRITE_Append))
	{
		UE_LOG(LogTemp, Error, TEXT("Could not append playtest feedback to %s."), *FeedbackPath);
		ClientReportFeedbackStatus(TEXT("The host could not save the report."));
		return;
	}

	LastFeedbackSubmissionTime = CurrentTime;
	UE_LOG(LogTemp, Log, TEXT("Saved a playtest feedback report from %s."), *PlayerName);
	
}

void AFNPlaytestPlayerController::ClientReportFeedbackStatus_Implementation(const FString& Message)
{
	if (PlaytestWidget)
	{
		PlaytestWidget->SetStatus(Message);
	}
}
