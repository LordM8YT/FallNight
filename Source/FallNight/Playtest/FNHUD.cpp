#include "FNHUD.h"

#include "FNBRPlayerController.h"
#include "FNCharacter.h"
#include "FNGameState.h"
#include "FNHealthComponent.h"
#include "FNInventoryComponent.h"
#include "FNPickup.h"
#include "FNPlayerState.h"
#include "FNHudWidget.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor White(0.95f, 0.95f, 0.92f);
	const FLinearColor Dim(0.7f, 0.7f, 0.68f);
	const FLinearColor Accent(1.f, 0.72f, 0.25f);
	const FLinearColor Danger(0.95f, 0.25f, 0.2f);
	const FLinearColor ShieldBlue(0.3f, 0.65f, 1.f);
	const FLinearColor Panel(0.f, 0.f, 0.f, 0.45f);
}

FString AFNHUD::FormatTime(float Seconds) const
{
	const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
}

void AFNHUD::DrawTextAt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter, bool bLarge)
{
	UFont* Font = bLarge ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	const float FinalScale = Scale * UIScale;
	if (bCenter)
	{
		float W = 0.f, H = 0.f;
		GetTextSize(Text, W, H, Font, FinalScale);
		X -= W * 0.5f;
	}
	// Small shadow for readability on bright backgrounds.
	DrawText(Text, FLinearColor(0, 0, 0, 0.8f), X + 1.5f, Y + 1.5f, Font, FinalScale);
	DrawText(Text, Color, X, Y, Font, FinalScale);
}

void AFNHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill)
{
	DrawRect(Panel, X, Y, W, H);
	DrawRect(Fill, X + 2.f, Y + 2.f, FMath::Max(0.f, (W - 4.f) * FMath::Clamp(Fraction, 0.f, 1.f)), H - 4.f);
}

void AFNHUD::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* PC = GetOwningPlayerController())
	{
		if (PC->IsLocalController())
		{
			Widget = CreateWidget<UFNHudWidget>(PC, UFNHudWidget::StaticClass());
			if (Widget)
			{
				Widget->AddToViewport(0);
			}
		}
	}
}

void AFNHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	UIScale = FMath::Clamp(Canvas->ClipY / 1080.f, 0.6f, 2.f);

	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	APlayerController* PC = GetOwningPlayerController();
	const AFNPlayerState* PS = PC ? PC->GetPlayerState<AFNPlayerState>() : nullptr;
	const AFNCharacter* Char = PC ? Cast<AFNCharacter>(PC->GetPawn()) : nullptr;

	if (Widget)
	{
		return;   // the UMG HUD draws everything, including the Lyra reticle
	}
	if (GS)
	{
		DrawMatchInfo(GS, PS);
		DrawKillFeed(GS);
	}
	if (Char && !Char->IsDead())
	{
		DrawPlayer(Char);
		DrawCrosshair(Char);
	}
	if (GS)
	{
		DrawDeadOrResults(GS, PS);
	}
}

void AFNHUD::DrawMatchInfo(const AFNGameState* GS, const AFNPlayerState* PS)
{
	const float CX = Canvas->ClipX * 0.5f;
	const float Y = 18.f * UIScale;
	const int32 Players = GS->PlayerArray.Num();
	switch (GS->Phase)
	{
	case EFNMatchPhase::WaitingForPlayers:
		DrawTextAt(FString::Printf(TEXT("VENTEROM  -  %d / %d spillere for start"), Players, GS->MinPlayersToStart), CX, Y, Accent, 1.1f, true);
		DrawTextAt(TEXT("Ingen skade i venterommet. Verten kan skrive FNStart i konsollen (~)."), CX, Y + 30.f * UIScale, Dim, 0.8f, true);
		break;
	case EFNMatchPhase::Countdown:
		DrawTextAt(FString::Printf(TEXT("KAMPEN STARTER OM %d"), FMath::CeilToInt(GS->GetPhaseSecondsLeft())), CX, Y, Accent, 1.6f, true, true);
		DrawTextAt(FString::Printf(TEXT("%d spillere"), Players), CX, Y + 50.f * UIScale, Dim, 0.9f, true);
		break;
	case EFNMatchPhase::InProgress:
	{
		DrawTextAt(FString::Printf(TEXT("I LIVE %d    KILLS %d"), GS->AliveCount, PS ? PS->Kills : 0), Canvas->ClipX - 300.f * UIScale, Y, White, 1.1f);
		FString Zone;
		FLinearColor ZoneColor = White;
		if (GS->IsZoneShrinking())
		{
			Zone = FString::Printf(TEXT("SONEN KRYMPER  (%s)"), *FormatTime(GS->ZoneShrinkEndTime - GS->GetServerWorldTimeSeconds()));
			ZoneColor = Accent;
		}
		else if (GS->bZoneActive && GS->GetSecondsUntilShrink() > 0.f)
		{
			Zone = FString::Printf(TEXT("Sonen krymper om %s"), *FormatTime(GS->GetSecondsUntilShrink()));
		}
		else
		{
			Zone = TEXT("Siste sone");
		}
		DrawTextAt(FString::Printf(TEXT("Fase %d/%d  -  %s"), GS->ZonePhaseIndex + 1, GS->ZoneNumPhases, *Zone), CX, Y, ZoneColor, 1.f, true);
		break;
	}
	default:
		break;
	}
}

void AFNHUD::DrawPlayer(const AFNCharacter* Char)
{
	const UFNHealthComponent* H = Char->Health;
	const UFNInventoryComponent* Inv = Char->Inventory;
	const float S = UIScale;
	const float Left = 30.f * S;
	const float Bottom = Canvas->ClipY - 40.f * S;

	// Health and shield, bottom left.
	DrawBar(Left, Bottom - 62.f * S, 320.f * S, 18.f * S, H->Shield / FMath::Max(1.f, H->MaxShield), ShieldBlue);
	DrawBar(Left, Bottom - 38.f * S, 320.f * S, 26.f * S, H->Health / FMath::Max(1.f, H->MaxHealth), H->Health < 30.f ? Danger : White);
	DrawTextAt(FString::Printf(TEXT("%d"), FMath::CeilToInt(H->Health)), Left + 330.f * S, Bottom - 42.f * S, White, 1.1f);
	DrawTextAt(FString::Printf(TEXT("%d"), FMath::CeilToInt(H->Shield)), Left + 330.f * S, Bottom - 66.f * S, ShieldBlue, 0.85f);
	DrawTextAt(FString::Printf(TEXT("[3] Medkit x%d    [4] Skjold x%d"), Inv->Meds, Inv->ShieldCells), Left, Bottom - 96.f * S, Dim, 0.8f);

	// Weapon, bottom right.
	const float Right = Canvas->ClipX - 40.f * S;
	if (const FFNWeaponDef* Def = Inv->GetActiveWeaponDef())
	{
		DrawTextAt(FString::Printf(TEXT("%d"), Inv->GetActiveMag()), Right - 250.f * S, Bottom - 72.f * S, Inv->GetActiveMag() == 0 ? Danger : White, 2.f, false, true);
		DrawTextAt(FString::Printf(TEXT("/ %d"), Inv->GetAmmo(Def->AmmoType)), Right - 140.f * S, Bottom - 50.f * S, Dim, 1.1f);
		DrawTextAt(Def->DisplayName.ToString().ToUpper(), Right - 250.f * S, Bottom - 96.f * S, Accent, 0.9f);
	}
	for (int32 i = 0; i < Inv->Slots.Num(); ++i)
	{
		const FFNWeaponSlot& Slot = Inv->Slots[i];
		const FFNWeaponDef* Def = FNWeapons::Find(Slot.WeaponId);
		const FString Label = FString::Printf(TEXT("[%d] %s"), i + 1, Def ? *Def->DisplayName.ToString() : TEXT("-"));
		DrawTextAt(Label, Right - 250.f * S + i * 130.f * S, Bottom - 4.f * S, i == Inv->ActiveSlot ? White : Dim, 0.75f);
	}

	// Busy bar (reload / healing), centre.
	if (Inv->Action != EFNInventoryAction::None && Inv->ActionDuration > 0.f)
	{
		const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
		const float Left01 = GS ? FMath::Clamp((Inv->ActionEndServerTime - GS->GetServerWorldTimeSeconds()) / Inv->ActionDuration, 0.f, 1.f) : 0.f;
		const TCHAR* What = Inv->Action == EFNInventoryAction::Reloading ? TEXT("Lader") : (Inv->Action == EFNInventoryAction::UsingMed ? TEXT("Bruker medkit") : TEXT("Lader skjold"));
		const float CX = Canvas->ClipX * 0.5f;
		const float CY = Canvas->ClipY * 0.5f + 70.f * S;
		DrawTextAt(What, CX, CY - 26.f * S, White, 0.85f, true);
		DrawBar(CX - 100.f * S, CY, 200.f * S, 10.f * S, 1.f - Left01, Accent);
	}

	// Pickup prompt.
	if (const AFNPickup* Pickup = Char->GetFocusedPickup())
	{
		DrawTextAt(FString::Printf(TEXT("[E] Plukk opp %s"), *Pickup->Data.GetLabel()), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 120.f * S, White, 1.f, true);
	}

	if (Char->IsHeadUnderWater())
	{
		DrawTextAt(TEXT("DU DRUKNER - KOM DEG PÅ LAND"), Canvas->ClipX * 0.5f, 130.f * S, Danger, 1.2f, true, true);
	}
	// Outside the zone.
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	if (GS && GS->Phase == EFNMatchPhase::InProgress && !GS->IsInsideZone(Char->GetActorLocation()))
	{
		DrawTextAt(TEXT("DU ER UTENFOR SONEN"), Canvas->ClipX * 0.5f, 90.f * S, Danger, 1.3f, true, true);
	}
}

void AFNHUD::DrawCrosshair(const AFNCharacter* Char)
{
	if (!Char->HasWeaponEquipped())
	{
		return;
	}
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	// Gap grows with spread (about 12 px per degree at 1080p).
	const float Gap = (4.f + Char->GetCurrentSpread() * 12.f) * UIScale;
	const float Len = 8.f * UIScale;
	const FLinearColor C(1.f, 1.f, 1.f, 0.9f);
	DrawLine(CX - Gap - Len, CY, CX - Gap, CY, C, 2.f);
	DrawLine(CX + Gap, CY, CX + Gap + Len, CY, C, 2.f);
	DrawLine(CX, CY - Gap - Len, CX, CY - Gap, C, 2.f);
	DrawLine(CX, CY + Gap, CX, CY + Gap + Len, C, 2.f);

	// Hit marker.
	if (const AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayerController()))
	{
		const float Age = GetWorld()->GetTimeSeconds() - PC->LastHitTime;
		if (Age < 0.25f)
		{
			const FLinearColor HC = PC->bLastHitKill ? Danger : (PC->bLastHitHead ? Accent : White);
			const float A = 6.f * UIScale, B = 14.f * UIScale;
			DrawLine(CX - B, CY - B, CX - A, CY - A, HC, 2.5f);
			DrawLine(CX + B, CY - B, CX + A, CY - A, HC, 2.5f);
			DrawLine(CX - B, CY + B, CX - A, CY + A, HC, 2.5f);
			DrawLine(CX + B, CY + B, CX + A, CY + A, HC, 2.5f);
		}
	}
}

void AFNHUD::DrawKillFeed(const AFNGameState* GS)
{
	const float Now = GetWorld()->GetTimeSeconds();
	float Y = 60.f * UIScale;
	const float X = Canvas->ClipX - 420.f * UIScale;
	int32 Shown = 0;
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0 && Shown < 5; --i)
	{
		const FFNKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.LocalTime > 8.f)
		{
			break;
		}
		FString Line;
		if (E.WeaponId == TEXT("Left"))
		{
			Line = FString::Printf(TEXT("%s forlot kampen"), *E.Victim);
		}
		else if (E.Killer.IsEmpty())
		{
			Line = FString::Printf(TEXT("%s døde%s"), *E.Victim, E.WeaponId == TEXT("Zone") ? TEXT(" i sonen") : (E.WeaponId == TEXT("Water") ? TEXT(" i havet") : TEXT("")));
		}
		else
		{
			const FFNWeaponDef* Def = FNWeapons::Find(E.WeaponId);
			Line = FString::Printf(TEXT("%s  [%s%s]  %s"), *E.Killer, Def ? *Def->DisplayName.ToString() : *E.WeaponId.ToString(), E.bHeadshot ? TEXT(", hode") : TEXT(""), *E.Victim);
		}
		DrawTextAt(Line, X, Y, White, 0.8f);
		Y += 24.f * UIScale;
		++Shown;
	}
}

void AFNHUD::DrawDeadOrResults(const AFNGameState* GS, const AFNPlayerState* PS)
{
	const float CX = Canvas->ClipX * 0.5f;
	const float S = UIScale;
	APlayerController* PC = GetOwningPlayerController();

	if (GS->Phase == EFNMatchPhase::Ended)
	{
		const float Y = Canvas->ClipY * 0.28f;
		DrawRect(Panel, CX - 380.f * S, Y - 20.f * S, 760.f * S, 300.f * S);
		const bool bWon = PS && PS->Placement == 1;
		DrawTextAt(bWon ? TEXT("DU VANT!") : FString::Printf(TEXT("VINNER: %s"), GS->WinnerName.IsEmpty() ? TEXT("ingen") : *GS->WinnerName), CX, Y, Accent, 1.8f, true, true);
		if (PS)
		{
			DrawTextAt(FString::Printf(TEXT("Din plass: #%d    Kills: %d    Skade: %d"), FMath::Max(1, PS->Placement), PS->Kills, PS->DamageDealt), CX, Y + 80.f * S, White, 1.f, true);
		}
		DrawTextAt(TEXT("Takk for at du tester FallNight! Hva fungerte, og hva var irriterende?"), CX, Y + 130.f * S, White, 0.85f, true);
		DrawTextAt(TEXT("F8: send rask tilbakemelding    F9: åpne Discord (discord.gg/FFrk7wfbHq)"), CX, Y + 160.f * S, Dim, 0.8f, true);
		DrawTextAt(FString::Printf(TEXT("Tilbake til venterommet om %d s"), FMath::CeilToInt(GS->GetPhaseSecondsLeft())), CX, Y + 220.f * S, Dim, 0.8f, true);
		return;
	}

	if (PC && !PC->GetPawn() && GS->Phase == EFNMatchPhase::InProgress)
	{
		const float Y = Canvas->ClipY - 170.f * S;
		if (PS && !PS->bAlive && PS->Placement > 0)
		{
			const FString By = PS->KilledBy.IsEmpty() ? FString() : FString::Printf(TEXT(" av %s"), *PS->KilledBy);
			DrawTextAt(FString::Printf(TEXT("Du ble eliminert%s  -  plass #%d"), *By, PS->Placement), CX, Y, Danger, 1.2f, true);
		}
		else
		{
			DrawTextAt(TEXT("Kampen er i gang. Du er med i neste runde."), CX, Y, Accent, 1.f, true);
		}
		const APawn* Target = Cast<APawn>(PC->GetViewTarget());
		const APlayerState* TargetPS = Target ? Target->GetPlayerState() : nullptr;
		if (TargetPS)
		{
			DrawTextAt(FString::Printf(TEXT("Ser på: %s   (venstre/høyre klikk for å bytte)"), *TargetPS->GetPlayerName()), CX, Y + 36.f * S, White, 0.85f, true);
		}
		DrawTextAt(TEXT("F8: tilbakemelding    F9: Discord"), CX, Y + 64.f * S, Dim, 0.75f, true);
	}
}
