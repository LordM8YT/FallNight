// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Engine/EngineBaseTypes.h"
#include "FNPlaytestSessionSubsystem.generated.h"

class FOnlineSessionSearch;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPlaytestStatusChanged, const FString&, Message);

UCLASS()
class FALLNIGHT_API UFNPlaytestSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category="Playtest")
	FPlaytestStatusChanged OnStatusChanged;

	UFUNCTION(BlueprintCallable, Category="Playtest")
	void HostPlaytestSession();

	UFUNCTION(BlueprintCallable, Category="Playtest")
	void FindAndJoinPlaytestSession();

	/** Main menu PLAY: join an open FallNight match if Steam finds one, otherwise host a new one. Without Steam
	 *  (or if Steam cannot create a lobby) it hosts a local listen server so the player always ends up in a lobby. */
	UFUNCTION(BlueprintCallable, Category="Playtest")
	void QuickPlay();
	bool IsQuickPlayRunning() const { return bQuickPlay; }

	UFUNCTION(BlueprintCallable, Category="Playtest")
	void JoinServerByAddress(const FString& Address);

	/** Destroys the Steam session if we host or joined one. */
	void LeavePlaytestSession();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** A message for the main menu (lost connection, last run crashed); empty when there is none. Clears it. */
	FString ConsumeMenuMessage();
	void SetMenuMessage(const FString& Message) { MenuMessage = Message; }
	bool LastRunCrashed() const { return bLastRunCrashed; }
	void ClearCrashFlag() { bLastRunCrashed = false; }

private:
	void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void OnFindSessionsComplete(bool bWasSuccessful);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	/** Steam friends list "Join game" / accepted invite (also +connect_lobby when the game was started from an invite). */
	void OnInviteAccepted(bool bWasSuccessful, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult);
	void JoinSearchResult(const FOnlineSessionSearchResult& Result);
	FDelegateHandle InviteAcceptedHandle;
	void ReportStatus(const FString& Message);
	void HandleNetworkFailure(UWorld* World, class UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	FString MenuMessage;
	bool bLastRunCrashed = false;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;

	TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> SessionInterface;
	TSharedPtr<FOnlineSessionSearch> SessionSearch;
	FDelegateHandle CreateSessionCompleteHandle;
	/** A create is in flight; a second HOST press must not tear it down. */
	bool bCreatePending = false;
	/** QuickPlay in progress: a failed search/join hosts instead, a failed Steam host falls back to an IP host. */
	bool bQuickPlay = false;
	bool bSearchFinished = false;
	void QuickPlayHostSteam();
	void QuickPlayHostLocal(const FString& Why);
	FDelegateHandle FindSessionsCompleteHandle;
	FDelegateHandle JoinSessionCompleteHandle;
};
