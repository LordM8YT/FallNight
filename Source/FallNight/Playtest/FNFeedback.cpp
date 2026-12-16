#include "FNFeedback.h"

#include "FNGameState.h"
#include "FNPlayerState.h"
#include "FNVersion.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "Containers/Ticker.h"

namespace FNFeedback
{
	static FString WebhookUrl()
	{
		static const TCHAR* Prefix = TEXT("https://discord.com/api/webhooks/");
		static FString Cached;
		static bool bLookedUp = false;
		if (bLookedUp)
		{
			return Cached;
		}

		FString Url;
		const TCHAR* Source = TEXT("none");
		GConfig->GetString(TEXT("FallNight.Feedback"), TEXT("DiscordWebhookUrl"), Url, GGameIni);
		if (Url.TrimStartAndEnd().StartsWith(Prefix)) { Source = TEXT("GGameIni"); }
		else
		{
			// The config cache does not always carry this custom section (packaged builds); read the
			// DefaultGame.ini text directly (it is inside the pak) and take the key line ourselves.
			Url.Reset();
			FString Text;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini"))))
			{
				TArray<FString> Lines;
				Text.ParseIntoArrayLines(Lines);
				bool bInSection = false;
				for (FString Line : Lines)
				{
					Line.TrimStartAndEndInline();
					if (Line.StartsWith(TEXT("[")))
					{
						bInSection = Line.Equals(TEXT("[FallNight.Feedback]"), ESearchCase::IgnoreCase);
						continue;
					}
					if (bInSection && Line.StartsWith(TEXT("DiscordWebhookUrl="), ESearchCase::IgnoreCase))
					{
						Url = Line.RightChop(18).TrimStartAndEnd().TrimQuotes();
						Source = TEXT("DefaultGame.ini text");
						break;
					}
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Feedback: could not read %s"), *(FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini")));
			}
		}
		Url.TrimStartAndEndInline();
		Cached = Url.StartsWith(Prefix) ? Url : FString();
		bLookedUp = true;
		// Never log the URL itself.
		UE_LOG(LogTemp, Display, TEXT("Feedback: Discord webhook %s (source: %s)."), Cached.IsEmpty() ? TEXT("NOT found") : TEXT("found"), Source);
		return Cached;
	}

	bool HasWebhook()
	{
		return !WebhookUrl().IsEmpty();
	}

	static FString Json(const FString& V)
	{
		FString E;
		E.Reserve(V.Len() + 16);
		for (TCHAR C : V)
		{
			switch (C)
			{
			case TEXT('\\'): E += TEXT("\\\\"); break;
			case TEXT('"'): E += TEXT("\\\""); break;
			case TEXT('\n'): E += TEXT("\\n"); break;
			case TEXT('\r'): break;
			case TEXT('\t'): E += TEXT("  "); break;
			default:
				if (C >= 32) { E.AppendChar(C); }
				break;
			}
		}
		return E;
	}

	const TArray<FQuestion>& Questions()
	{
		// Patrick's playtest questions. Scales are 1 (bad) - 5 (great) unless noted.
		static const TArray<FQuestion> Q = {
			{ TEXT("How did the gunplay feel? (1-5)"), { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5") } },
			{ TEXT("Did movement feel responsive? (1-5)"), { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5") } },
			{ TEXT("Was loot easy to find and understand?"), { TEXT("Yes"), TEXT("Partly"), TEXT("No") } },
			{ TEXT("Was the map interesting to explore? (1-5)"), { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5") } },
			{ TEXT("Was the match too short or too long?"), { TEXT("Too short"), TEXT("Just right"), TEXT("Too long") } },
			{ TEXT("Did you encounter bugs or technical problems?"), { TEXT("No"), TEXT("Yes") } },
			{ TEXT("Would you play again?"), { TEXT("Yes"), TEXT("Maybe"), TEXT("No") } },
		};
		return Q;
	}

	TArray<TPair<FString, FString>> GatherContext(APlayerController* PC, float AverageFps)
	{
		TArray<TPair<FString, FString>> F;
		UWorld* World = PC ? PC->GetWorld() : nullptr;
		const AFNGameState* GS = World ? World->GetGameState<AFNGameState>() : nullptr;
		const AFNPlayerState* PS = PC ? PC->GetPlayerState<AFNPlayerState>() : nullptr;
		F.Add({ TEXT("Build"), FN_PLAYTEST_VERSION });
		F.Add({ TEXT("Map"), World ? World->GetMapName().Replace(TEXT("UEDPIE_0_"), TEXT("")) : FString(TEXT("-")) });
		FString Mode = TEXT("Menu");
		if (World && World->GetNetMode() != NM_Standalone)
		{
			Mode = GS && GS->bRespawnEnabled ? TEXT("BR + respawn") : TEXT("Classic BR");
			Mode += World->GetNetMode() == NM_Client ? TEXT(" (client)") : TEXT(" (host)");
		}
		F.Add({ TEXT("Mode"), Mode });
		F.Add({ TEXT("Placement"), PS && PS->Placement > 0 ? FString::Printf(TEXT("#%d"), PS->Placement) : FString(TEXT("-")) });
		F.Add({ TEXT("Kills"), PS ? FString::FromInt(PS->Kills) : FString(TEXT("-")) });
		F.Add({ TEXT("Players"), GS ? FString::FromInt(GS->PlayerArray.Num()) : FString(TEXT("-")) });
		F.Add({ TEXT("Avg FPS (1 min)"), FString::Printf(TEXT("%.0f"), AverageFps) });
		F.Add({ TEXT("GPU"), FPlatformMisc::GetPrimaryGPUBrand().Left(60) });
		F.Add({ TEXT("Ping"), PS ? FString::Printf(TEXT("%.0f ms"), PS->GetPingInMilliseconds()) : FString(TEXT("-")) });
		return F;
	}

	static void SaveLocal(const FString& Title, const FString& Description, const TArray<TPair<FString, FString>>& Fields)
	{
		FString Txt = FString::Printf(TEXT("==== %s  %s\n%s\n"), *FDateTime::UtcNow().ToIso8601(), *Title, *Description);
		for (const TPair<FString, FString>& P : Fields)
		{
			Txt += FString::Printf(TEXT("%s: %s\n"), *P.Key, *P.Value);
		}
		const FString Dir = FPaths::ProjectSavedDir() / TEXT("PlaytestFeedback");
		IFileManager::Get().MakeDirectory(*Dir, true);
		FFileHelper::SaveStringToFile(Txt + TEXT("\n"), *(Dir / TEXT("sent_reports.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	}

	bool Send(const FString& Title, const FString& Description, const TArray<TPair<FString, FString>>& Fields, int32 Color, TFunction<void(bool)> OnDone)
	{
		SaveLocal(Title, Description, Fields);
		const FString Url = WebhookUrl();
		if (Url.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Feedback: no Discord webhook configured, report saved locally only."));
			if (OnDone) { OnDone(false); }
			return false;
		}
		FString FieldJson;
		for (int32 i = 0; i < Fields.Num() && i < 25; ++i)
		{
			const FString V = Fields[i].Value.IsEmpty() ? FString(TEXT("-")) : Fields[i].Value;
			FieldJson += FString::Printf(TEXT("%s{\"name\":\"%s\",\"value\":\"%s\",\"inline\":%s}"), i ? TEXT(",") : TEXT(""),
				*Json(Fields[i].Key.Left(250)), *Json(V.Left(1000)), V.Len() < 40 ? TEXT("true") : TEXT("false"));
		}
		const FString Body = FString::Printf(
			TEXT("{\"username\":\"FallNight playtest\",\"allowed_mentions\":{\"parse\":[]},\"embeds\":[{\"title\":\"%s\",\"description\":\"%s\",\"color\":%d,\"fields\":[%s],\"timestamp\":\"%s\"}]}"),
			*Json(Title.Left(250)), *Json(Description.Left(3800)), Color, *FieldJson, *FDateTime::UtcNow().ToIso8601());

		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
		Req->SetURL(Url);
		Req->SetVerb(TEXT("POST"));
		Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Req->SetContentAsString(Body);
		Req->OnProcessRequestComplete().BindLambda([OnDone](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			const int32 Code = Resp.IsValid() ? Resp->GetResponseCode() : 0;
			const bool bSuccess = bOk && Code >= 200 && Code < 300;
			UE_LOG(LogTemp, Display, TEXT("Feedback upload: %s (HTTP %d)"), bSuccess ? TEXT("sent") : TEXT("failed"), Code);
			if (OnDone) { OnDone(bSuccess); }
		});
		const bool bStarted = Req->ProcessRequest();
		if (!bStarted) { UE_LOG(LogTemp, Warning, TEXT("Feedback: HTTP request could not start.")); }
		return bStarted;
	}

	bool SendCrashReport(TFunction<void(bool)> OnDone)
	{
		// On start the engine renames the previous log to FallNight-backup-<date>.log; take the newest one.
		TArray<FString> Logs;
		const FString Dir = FPaths::ProjectLogDir();
		IFileManager::Get().FindFiles(Logs, *(Dir / TEXT("*-backup-*.log")), true, false);
		FString Newest;
		FDateTime NewestTime = FDateTime::MinValue();
		for (const FString& L : Logs)
		{
			const FDateTime T = IFileManager::Get().GetTimeStamp(*(Dir / L));
			if (T > NewestTime) { NewestTime = T; Newest = Dir / L; }
		}
		FString Summary;
		TArray<FString> Lines;
		if (!Newest.IsEmpty() && FFileHelper::LoadFileToStringArray(Lines, *Newest))
		{
			TArray<FString> Picked;
			for (const FString& L : Lines)
			{
				if (L.Contains(TEXT("Error")) || L.Contains(TEXT("Fatal")) || L.Contains(TEXT("Critical")) || L.Contains(TEXT("Assertion")) || L.Contains(TEXT("Exception")))
				{
					Picked.Add(L.Left(180));
				}
			}
			const int32 Start = FMath::Max(0, Picked.Num() - 30);
			for (int32 i = Start; i < Picked.Num(); ++i) { Summary += Picked[i] + TEXT("\n"); }
			if (Lines.Num() > 0)
			{
				Summary += TEXT("--- last lines ---\n");
				for (int32 i = FMath::Max(0, Lines.Num() - 6); i < Lines.Num(); ++i) { Summary += Lines[i].Left(180) + TEXT("\n"); }
			}
		}
		if (Summary.IsEmpty())
		{
			Summary = TEXT("(no log from the previous run was found)");
		}
		// Strip anything that looks like the user's folder name from paths.
		const FString Home = FPlatformProcess::UserDir();
		Summary.ReplaceInline(*Home, TEXT("<user>/"));
		Summary.ReplaceInline(FPlatformProcess::ComputerName(), TEXT("<pc>"));
		Summary.ReplaceInline(FPlatformProcess::UserName(), TEXT("<user>"));
		TArray<TPair<FString, FString>> F;
		F.Add({ TEXT("Build"), FN_PLAYTEST_VERSION });
		F.Add({ TEXT("GPU"), FPlatformMisc::GetPrimaryGPUBrand().Left(60) });
		F.Add({ TEXT("Log"), FPaths::GetCleanFilename(Newest) });
		return Send(TEXT("Crash report (previous run closed unexpectedly)"), FString::Printf(TEXT("```\n%s```"), *Summary.Right(3600)), F, 0xC0392B, MoveTemp(OnDone));
	}
}

#if !UE_BUILD_SHIPPING
// Developer check of the webhook: sends one clearly marked TEST message.
static FAutoConsoleCommand GFNTestFeedbackWebhook(
	TEXT("FN.TestFeedbackWebhook"),
	TEXT("Send one TEST embed to the feedback webhook."),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		// Wait a few seconds so the HTTP module is up when this runs from -ExecCmds at startup.
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) {
		TArray<TPair<FString, FString>> F;
		F.Add({ TEXT("Build"), FN_PLAYTEST_VERSION });
		F.Add({ TEXT("GPU"), FPlatformMisc::GetPrimaryGPUBrand().Left(60) });
		F.Add({ TEXT("Fun overall"), TEXT("5") });
		const bool bStarted = FNFeedback::Send(TEXT("TEST - FallNight feedback webhook"),
			TEXT("TEST message (developer check by Claude) to confirm that F8 reports reach this channel. No action needed."), F, 0x3498DB);
		UE_LOG(LogTemp, Display, TEXT("FN.TestFeedbackWebhook: request started=%d"), bStarted ? 1 : 0);
		return false; }), 5.f);
	}));
#endif
