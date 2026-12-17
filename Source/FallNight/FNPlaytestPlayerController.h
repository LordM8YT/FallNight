// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "FallNightPlayerController.h"
#include "FNPlaytestPlayerController.generated.h"

class UFNPlaytestWidget;

UCLASS()
class FALLNIGHT_API AFNPlaytestPlayerController : public AFallNightPlayerController
{
	GENERATED_BODY()

public:
	AFNPlaytestPlayerController();
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	/** Sends the F8 report (Discord webhook + local backup + the host's CSV). False when rate limited. */
	bool SubmitPlaytestFeedback(const FString& Feedback, const TArray<int32>& Answers);
	virtual void PlayerTick(float DeltaTime) override;
	float GetAverageFps() const { return AverageFps; }

	void SetPlaytestPanelOpen(bool bIsOpen);
	/** F8; also a console command (FNFeedback) for scripted tests. */
	void TogglePlaytestPanel();
	UFUNCTION(Exec) void FNFeedback() { TogglePlaytestPanel(); }

	UFUNCTION(Server, Reliable)
	void ServerSubmitPlaytestFeedback(const FString& Feedback, const FString& Meta);

	UFUNCTION(Client, Reliable)
	void ClientReportFeedbackStatus(const FString& Message);

protected:
	UPROPERTY()
	TObjectPtr<UFNPlaytestWidget> PlaytestWidget;

private:

	float LastFeedbackSubmissionTime = -1000.0f;
	double LastLocalReportTime = -1000.0;
	float AverageFps = 0.f;
};
