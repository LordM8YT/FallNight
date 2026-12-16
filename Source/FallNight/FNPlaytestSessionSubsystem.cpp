// Copyright Epic Games, Inc. All Rights Reserved.

#include "FNPlaytestSessionSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSubsystemNames.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "FNVersion.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	constexpr int32 PlaytestPlayerLimit = 20;
	const TCHAR* PlaytestMap = TEXT("/Game/FallNight/Playtest/L_FN_Sildholmen");
}

void UFNPlaytestSessionSubsystem::HostPlaytestSession()
{
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
	if (!OnlineSubsystem)
	{
		ReportStatus(TEXT("Steam is not available. Start the game through Steam."));
		return;
	}

	SessionInterface = OnlineSubsystem->GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		ReportStatus(TEXT("Could not find the Steam session service."));
		return;
	}

	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		ReportStatus(TEXT("You are already hosting a match."));
		return;
	}
	if (bCreatePending)
	{
		ReportStatus(TEXT("Creating the Steam match... please wait."));
		return;
	}
	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		// A session left over from an earlier attempt blocks a new one: close it, then the player presses Host again.
		SessionInterface->DestroySession(NAME_GameSession);
		ReportStatus(TEXT("Closed an old Steam match. Press Host again."));
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = PlaytestPlayerLimit;
	Settings.bIsLANMatch = OnlineSubsystem->GetSubsystemName() == TEXT("NULL");
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bAllowInvites = true;
	Settings.bUsesPresence = !Settings.bIsLANMatch;
	Settings.bUseLobbiesIfAvailable = !Settings.bIsLANMatch;
	Settings.Set(FName(TEXT("MAPNAME")), FString(PlaytestMap), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	// Our own key, so a search only returns FallNight lobbies (needed on the shared Steam test app 480).
	Settings.Set(FName(TEXT("FALLNIGHT_PT")), FString(TEXT("1")), EOnlineDataAdvertisementType::ViaOnlineService);

	CreateSessionCompleteHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnCreateSessionComplete));

	if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings))
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		ReportStatus(TEXT("Steam could not create a playtest match."));
		return;
	}
	bCreatePending = true;

	ReportStatus(TEXT("Creating Steam match..."));
}

void UFNPlaytestSessionSubsystem::QuickPlay()
{
	if (bQuickPlay || bCreatePending)
	{
		ReportStatus(TEXT("Already looking for a match... please wait."));
		return;
	}
	IOnlineSubsystem* OSS = Online::GetSubsystem(GetWorld());
	if (!OSS || OSS->GetSubsystemName() != STEAM_SUBSYSTEM || !OSS->GetSessionInterface().IsValid())
	{
		QuickPlayHostLocal(TEXT("Steam is not running"));
		return;
	}
	bQuickPlay = true;
	bSearchFinished = false;
	UE_LOG(LogTemp, Display, TEXT("FNSession: QuickPlay - searching for an open match first."));
	FindAndJoinPlaytestSession();
	// The completion callback may already have run (synchronous failure) and handled it; only act if the search never started.
	if (bQuickPlay && !bSearchFinished && !bCreatePending && !FindSessionsCompleteHandle.IsValid())
	{
		// The search could not even start: host instead.
		QuickPlayHostSteam();
	}
}

void UFNPlaytestSessionSubsystem::QuickPlayHostSteam()
{
	UE_LOG(LogTemp, Display, TEXT("FNSession: QuickPlay - no open match, hosting a new Steam match."));
	ReportStatus(TEXT("No open match found - starting a new one. Friends can join you from the Steam friends list."));
	SessionInterface = Online::GetSubsystem(GetWorld()) ? Online::GetSubsystem(GetWorld())->GetSessionInterface() : nullptr;
	if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(NAME_GameSession))
	{
		// An old session (earlier attempt) blocks a new one: destroy it, then host when Steam confirms.
		TWeakObjectPtr<UFNPlaytestSessionSubsystem> Weak(this);
		TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
		*Handle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateLambda(
			[Weak, Handle](FName, bool)
			{
				if (Weak.IsValid() && Weak->SessionInterface.IsValid())
				{
					Weak->SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(*Handle);
					Weak->HostPlaytestSession();
				}
			}));
		SessionInterface->DestroySession(NAME_GameSession);
		return;
	}
	HostPlaytestSession();
	if (!bCreatePending && bQuickPlay)
	{
		QuickPlayHostLocal(TEXT("Steam could not create a match"));
	}
}

void UFNPlaytestSessionSubsystem::QuickPlayHostLocal(const FString& Why)
{
	bQuickPlay = false;
	UE_LOG(LogTemp, Display, TEXT("FNSession: QuickPlay - hosting a local match (%s)."), *Why);
	ReportStatus(FString::Printf(TEXT("%s - starting a local match. Friends can join with JOIN BY IP (UDP 7777)."), *Why));
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, FName(PlaytestMap), true, TEXT("listen"));
	}
}

void UFNPlaytestSessionSubsystem::FindAndJoinPlaytestSession()
{
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
	if (!OnlineSubsystem)
	{
		ReportStatus(TEXT("Steam is not available. Start the game through Steam."));
		return;
	}

	SessionInterface = OnlineSubsystem->GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		ReportStatus(TEXT("Could not find the Steam session service."));
		return;
	}

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->MaxSearchResults = 50;
	SessionSearch->bIsLanQuery = OnlineSubsystem->GetSubsystemName() == TEXT("NULL");
	SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, !SessionSearch->bIsLanQuery, EOnlineComparisonOp::Equals);
	if (!SessionSearch->bIsLanQuery)
	{
		SessionSearch->QuerySettings.Set(FName(TEXT("FALLNIGHT_PT")), FString(TEXT("1")), EOnlineComparisonOp::Equals);
	}

	FindSessionsCompleteHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnFindSessionsComplete));

	if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef()))
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		ReportStatus(TEXT("Could not search for Steam matches."));
		return;
	}

	ReportStatus(TEXT("Searching for open playtest matches..."));
}

void UFNPlaytestSessionSubsystem::JoinServerByAddress(const FString& Address)
{
	const FString TrimmedAddress = Address.TrimStartAndEnd();
	if (TrimmedAddress.IsEmpty() || TrimmedAddress.Len() > 255 || TrimmedAddress.Contains(TEXT("://")))
	{
		ReportStatus(TEXT("Enter the server address as ip:port, for example 127.0.0.1:7777."));
		return;
	}

	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		ReportStatus(TEXT("Could not find the local player."));
		return;
	}

	PlayerController->ClientTravel(TrimmedAddress, TRAVEL_Absolute);
	ReportStatus(FString::Printf(TEXT("Kobler til %s…"), *TrimmedAddress));
}

void UFNPlaytestSessionSubsystem::OnCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	bCreatePending = false;
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
	}

	if (!bWasSuccessful)
	{
		UE_LOG(LogTemp, Warning, TEXT("FNSession: CreateSession failed (see the LogOnline line above for the Steam result)."));
		if (SessionInterface.IsValid())
		{
			SessionInterface->DestroySession(NAME_GameSession);
		}
		if (bQuickPlay)
		{
			QuickPlayHostLocal(TEXT("Steam could not create a match lobby"));
			return;
		}
		ReportStatus(TEXT("Steam could not create the match lobby. Check that Steam is online (Steam > Go Online) and not logged in somewhere else (for example steamcmd), then try again. Without Steam: use HOST BY IP."));
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		ReportStatus(TEXT("Could not find the game world to start the playtest."));
		return;
	}

	bQuickPlay = false;
	ReportStatus(TEXT("Steam match is ready. Starting the map..."));
	// OpenLevel with "listen" (not seamless ServerTravel): from a standalone game only a full map load starts the
	// listen server. ServerTravel stayed standalone, so the main menu came back and nobody could join.
	UE_LOG(LogTemp, Display, TEXT("FNSession: Steam lobby created, opening %s as listen server."), PlaytestMap);
	UGameplayStatics::OpenLevel(World, FName(PlaytestMap), true, TEXT("listen"));
}

void UFNPlaytestSessionSubsystem::OnFindSessionsComplete(bool bWasSuccessful)
{
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
	}

	FindSessionsCompleteHandle.Reset();
	bSearchFinished = true;
	if (!bWasSuccessful || !SessionSearch.IsValid())
	{
		if (bQuickPlay)
		{
			QuickPlayHostSteam();
			return;
		}
		ReportStatus(TEXT("The Steam search failed. Try again."));
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("FNSession: Steam search found %d match(es)."), SessionSearch->SearchResults.Num());
	for (const FOnlineSessionSearchResult& R : SessionSearch->SearchResults)
	{
		UE_LOG(LogTemp, Display, TEXT("FNSession:   host=%s open=%d/%d ping=%d build=0x%08x valid=%d"), *R.Session.OwningUserName,
			R.Session.NumOpenPublicConnections, R.Session.SessionSettings.NumPublicConnections, R.PingInMs, R.Session.SessionSettings.BuildUniqueId, R.IsValid());
	}
	const FOnlineSessionSearchResult* Result = SessionSearch->SearchResults.FindByPredicate(
		[](const FOnlineSessionSearchResult& SearchResult)
		{
			return SearchResult.IsValid() && SearchResult.Session.NumOpenPublicConnections > 0;
		});

	if (!Result && bQuickPlay)
	{
		QuickPlayHostSteam();
		return;
	}
	if (!Result)
	{
		ReportStatus(TEXT("No open playtest matches found. Both players need the same game version and Steam online. Tip: the host can invite you from the Steam friends list (Shift+Tab), or use JOIN BY IP."));
		return;
	}
	ReportStatus(FString::Printf(TEXT("Found %s's match. Joining..."), *Result->Session.OwningUserName));
	JoinSearchResult(*Result);
}

void UFNPlaytestSessionSubsystem::JoinSearchResult(const FOnlineSessionSearchResult& Result)
{
	if (!SessionInterface.IsValid())
	{
		if (IOnlineSubsystem* OSS = IOnlineSubsystem::Get()) { SessionInterface = OSS->GetSessionInterface(); }
	}
	if (!SessionInterface.IsValid())
	{
		ReportStatus(TEXT("Could not find the Steam session service."));
		return;
	}
	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		// Leave the old session first (for example our own lobby), then join.
		TWeakObjectPtr<UFNPlaytestSessionSubsystem> Weak(this);
		TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
		const FOnlineSessionSearchResult Copy = Result;
		*Handle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateLambda(
			[Weak, Handle, Copy](FName, bool)
			{
				if (Weak.IsValid() && Weak->SessionInterface.IsValid())
				{
					Weak->SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(*Handle);
					if (!Weak->SessionInterface->GetNamedSession(NAME_GameSession))
					{
						Weak->JoinSearchResult(Copy);
					}
				}
			}));
		SessionInterface->DestroySession(NAME_GameSession);
		return;
	}

	JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnJoinSessionComplete));

	if (!SessionInterface->JoinSession(0, NAME_GameSession, Result))
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
		ReportStatus(TEXT("Could not join the Steam match."));
		return;
	}

	ReportStatus(TEXT("Joining playtest match..."));
}

void UFNPlaytestSessionSubsystem::OnInviteAccepted(bool bWasSuccessful, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
	UE_LOG(LogTemp, Display, TEXT("FNSession: Steam invite / friend join accepted (ok=%d, valid=%d, host=%s)."), bWasSuccessful, InviteResult.IsValid(), *InviteResult.Session.OwningUserName);
	if (!bWasSuccessful || !InviteResult.IsValid())
	{
		MenuMessage = TEXT("Could not join your friend's match through Steam. Ask them to host again, or use JOIN BY IP.");
		ReportStatus(MenuMessage);
		return;
	}
	ReportStatus(FString::Printf(TEXT("Joining %s's match..."), *InviteResult.Session.OwningUserName));
	JoinSearchResult(InviteResult);
}

void UFNPlaytestSessionSubsystem::OnJoinSessionComplete(
	FName SessionName,
	EOnJoinSessionCompleteResult::Type Result)
{
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	}

	UE_LOG(LogTemp, Display, TEXT("FNSession: JoinSession result %s"), LexToString(Result));
	if (Result != EOnJoinSessionCompleteResult::Success && bQuickPlay)
	{
		// The match we found filled up or closed while we joined: start our own.
		QuickPlayHostSteam();
		return;
	}
	bQuickPlay = false;
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		ReportStatus(Result == EOnJoinSessionCompleteResult::SessionIsFull ? TEXT("That match is full.")
			: Result == EOnJoinSessionCompleteResult::SessionDoesNotExist ? TEXT("That match no longer exists (the host left).")
			: FString::Printf(TEXT("Could not join the playtest match (%s)."), LexToString(Result)));
		return;
	}

	FString ConnectString;
	if (!SessionInterface.IsValid() ||
		!SessionInterface->GetResolvedConnectString(SessionName, ConnectString))
	{
		ReportStatus(TEXT("Steam could not find the connection address."));
		return;
	}

	if (APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		UE_LOG(LogTemp, Display, TEXT("FNSession: travelling to host %s"), *ConnectString);
		PlayerController->ClientTravel(ConnectString, TRAVEL_Absolute);
		ReportStatus(TEXT("Connecting to the playtest..."));
	}
	else
	{
		ReportStatus(TEXT("Could not find the local player for the connection."));
	}
}

void UFNPlaytestSessionSubsystem::ReportStatus(const FString& Message)
{
	OnStatusChanged.Broadcast(Message);
}

void UFNPlaytestSessionSubsystem::LeavePlaytestSession()
{
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
	IOnlineSessionPtr Sessions = OnlineSubsystem ? OnlineSubsystem->GetSessionInterface() : nullptr;
	if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

namespace
{
	FString RunMarkerPath() { return FPaths::ProjectSavedDir() / TEXT("FNRunning.marker"); }
}

void UFNPlaytestSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Display, TEXT("FallNight playtest build %s"), FN_PLAYTEST_VERSION);
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
	}
	if (IOnlineSubsystem* OSS = IOnlineSubsystem::Get())
	{
		if (IOnlineSessionPtr Sessions = OSS->GetSessionInterface())
		{
			InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(
				FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &ThisClass::OnInviteAccepted));
			UE_LOG(LogTemp, Display, TEXT("FNSession: online subsystem %s, listening for Steam invites / friend joins."), *OSS->GetSubsystemName().ToString());
		}
	}
	if (!GIsEditor)
	{
		// A marker left from the last run means it did not shut down cleanly.
		if (IFileManager::Get().FileExists(*RunMarkerPath()))
		{
			bLastRunCrashed = true;
			MenuMessage = TEXT("FallNight closed unexpectedly last time. Press SEND CRASH REPORT to send us a short log summary (no PC name or IP).");
		}
		FFileHelper::SaveStringToFile(FString(FN_PLAYTEST_VERSION), *RunMarkerPath());
	}
}

void UFNPlaytestSessionSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	if (IOnlineSubsystem* OSS = IOnlineSubsystem::Get())
	{
		if (IOnlineSessionPtr Sessions = OSS->GetSessionInterface())
		{
			Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
		}
	}
	if (!GIsEditor)
	{
		IFileManager::Get().Delete(*RunMarkerPath(), false, true, true);
	}
	Super::Deinitialize();
}

FString UFNPlaytestSessionSubsystem::ConsumeMenuMessage()
{
	FString M = MoveTemp(MenuMessage);
	MenuMessage.Reset();
	return M;
}

void UFNPlaytestSessionSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	UE_LOG(LogTemp, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(FailureType), *ErrorString);
	// The engine broadcasts this on the host too when a *client* connection times out. A host must not
	// close its own lobby (and show "connection to host lost") because one player dropped.
	const UWorld* W = World ? World : GetWorld();
	if (!W || W->GetNetMode() != NM_Client)
	{
		UE_LOG(LogTemp, Log, TEXT("Network failure ignored: this machine is not a client."));
		return;
	}
	switch (FailureType)
	{
	case ENetworkFailure::ConnectionLost:
	case ENetworkFailure::ConnectionTimeout:
	case ENetworkFailure::FailureReceived:
		MenuMessage = TEXT("Connection to host lost. The host may have left or lost their connection.");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		MenuMessage = TEXT("Could not join: you and the host have different game versions. Update through Steam.");
		break;
	default:
		MenuMessage = FString::Printf(TEXT("Disconnected from the host (%s)."), ENetworkFailure::ToString(FailureType));
		break;
	}
	LeavePlaytestSession();
}

void UFNPlaytestSessionSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	UE_LOG(LogTemp, Warning, TEXT("Travel failure %s: %s"), ETravelFailure::ToString(FailureType), *ErrorString);
	// On a hosting machine these are about a client that could not load the map, not about us.
	const UWorld* W = GetWorld();
	if (W && (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer))
	{
		UE_LOG(LogTemp, Log, TEXT("Travel failure ignored on the host."));
		return;
	}
	MenuMessage = TEXT("Could not reach the host. Check the IP address, and that the host has opened UDP port 7777.");
	LeavePlaytestSession();
}
