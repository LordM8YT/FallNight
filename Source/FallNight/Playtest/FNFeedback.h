// FallNight playtest feedback: F8 reports and crash reports go to the team's Discord channel through a webhook
// ([FallNight.Feedback] DiscordWebhookUrl in DefaultGame.ini; empty = off) and are always saved locally as a backup.
// Never sends PC name, IP or Steam ID.

#pragma once

#include "CoreMinimal.h"

class APlayerController;

namespace FNFeedback
{
	struct FQuestion
	{
		const TCHAR* Label;
		TArray<FString> Options;
	};

	/** The 7 fixed questions in the F8 panel. Answer -1 = skipped. */
	FALLNIGHT_API const TArray<FQuestion>& Questions();

	/** Builds the context fields (build, map, mode, placement, kills, players, FPS, GPU) from the local player. */
	FALLNIGHT_API TArray<TPair<FString, FString>> GatherContext(APlayerController* PC, float AverageFps);

	/** Posts a Discord embed (async) and appends the report to Saved/PlaytestFeedback/sent_reports.txt. Returns false when no webhook is set. */
	FALLNIGHT_API bool Send(const FString& Title, const FString& Description, const TArray<TPair<FString, FString>>& Fields, int32 Color,
		TFunction<void(bool)> OnDone = nullptr);

	/** Crash report from the previous run's log (last ~30 error lines). */
	FALLNIGHT_API bool SendCrashReport(TFunction<void(bool)> OnDone = nullptr);

	FALLNIGHT_API bool HasWebhook();
}
