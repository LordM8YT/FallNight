#include "FNGameState.h"

#include "FNZoneVisual.h"
#include "FNAudio.h"
#include "FNRadio.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AFNGameState::AFNGameState()
{
}

void AFNGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNGameState, Phase);
	DOREPLIFETIME(AFNGameState, PhaseEndServerTime);
	DOREPLIFETIME(AFNGameState, AliveCount);
	DOREPLIFETIME(AFNGameState, MinPlayersToStart);
	DOREPLIFETIME(AFNGameState, MaxPlayers);
	DOREPLIFETIME(AFNGameState, MatchNumber);
	DOREPLIFETIME(AFNGameState, WinnerName);
	DOREPLIFETIME(AFNGameState, bRespawnEnabled);
	DOREPLIFETIME(AFNGameState, RespawnCutoffPhase);
	DOREPLIFETIME(AFNGameState, bZoneActive);
	DOREPLIFETIME(AFNGameState, ZonePhaseIndex);
	DOREPLIFETIME(AFNGameState, ZoneNumPhases);
	DOREPLIFETIME(AFNGameState, ZoneStartCenter);
	DOREPLIFETIME(AFNGameState, ZoneStartRadius);
	DOREPLIFETIME(AFNGameState, ZoneEndCenter);
	DOREPLIFETIME(AFNGameState, ZoneEndRadius);
	DOREPLIFETIME(AFNGameState, ZoneShrinkStartTime);
	DOREPLIFETIME(AFNGameState, ZoneShrinkEndTime);
	DOREPLIFETIME(AFNGameState, ZoneDamagePerSecond);
	DOREPLIFETIME(AFNGameState, ZoneRevealTime);
}

void AFNGameState::BeginPlay()
{
	Super::BeginPlay();
	// Every machine that renders spawns its own zone wall; it reads the replicated values above.
	if (GetNetMode() != NM_DedicatedServer && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ZoneVisual = GetWorld()->SpawnActor<AFNZoneVisual>(AFNZoneVisual::StaticClass(), FTransform::Identity, Params);
	}
}

void AFNGameState::MulticastKillFeed_Implementation(const FString& Killer, const FString& Victim, FName WeaponId, bool bHeadshot)
{
	FFNKillFeedEntry Entry;
	Entry.Killer = Killer;
	Entry.Victim = Victim;
	Entry.WeaponId = WeaponId;
	Entry.bHeadshot = bHeadshot;
	Entry.LocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	KillFeed.Add(Entry);
	if (KillFeed.Num() > 12)
	{
		KillFeed.RemoveAt(0, KillFeed.Num() - 12);
	}
}

void AFNGameState::MulticastClearKillFeed_Implementation()
{
	KillFeed.Reset();
}

void AFNGameState::MulticastRadio_Implementation(uint8 MessageId, uint8 PlaceId, uint8 AnchorIndex, FVector_NetQuantize TraceCenter, float TraceRadius)
{
	FFNRadioEntry E;
	E.MessageId = MessageId;
	E.PlaceId = PlaceId;
	E.AnchorIndex = AnchorIndex;
	E.TraceCenter = TraceCenter;
	E.TraceRadius = TraceRadius;
	E.LocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	RadioLog.Add(E);
	if (RadioLog.Num() > 12)
	{
		RadioLog.RemoveAt(0, RadioLog.Num() - 12);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		FNAudio::RadioIncoming(GetWorld());
	}
	UE_LOG(LogTemp, Display, TEXT("FNRadio received: %s"), *FNRadio::FormatMessage(MessageId, PlaceId));
}

void AFNGameState::MulticastClearRadio_Implementation()
{
	RadioLog.Reset();
}

static float ZoneAlpha(const AFNGameState* GS){
	const float Now = GS->GetServerWorldTimeSeconds();
	if (Now <= GS->ZoneShrinkStartTime || GS->ZoneShrinkEndTime <= GS->ZoneShrinkStartTime)
	{
		return Now >= GS->ZoneShrinkEndTime && GS->ZoneShrinkEndTime > 0.f ? 1.f : 0.f;
	}
	return FMath::Clamp((Now - GS->ZoneShrinkStartTime) / (GS->ZoneShrinkEndTime - GS->ZoneShrinkStartTime), 0.f, 1.f);
}

FVector AFNGameState::GetZoneCenter() const
{
	return FMath::Lerp(ZoneStartCenter, ZoneEndCenter, ZoneAlpha(this));
}

float AFNGameState::GetZoneRadius() const
{
	return FMath::Lerp(ZoneStartRadius, ZoneEndRadius, ZoneAlpha(this));
}

bool AFNGameState::IsInsideZone(const FVector& Location) const
{
	if (!bZoneActive)
	{
		return true;
	}
	return FVector::DistSquared2D(Location, GetZoneCenter()) <= FMath::Square(GetZoneRadius());
}

float AFNGameState::GetSecondsUntilShrink() const
{
	return FMath::Max(0.f, ZoneShrinkStartTime - GetServerWorldTimeSeconds());
}

bool AFNGameState::IsZoneShrinking() const
{
	const float Now = GetServerWorldTimeSeconds();
	return bZoneActive && Now >= ZoneShrinkStartTime && Now < ZoneShrinkEndTime;
}

float AFNGameState::GetPhaseSecondsLeft() const
{
	return PhaseEndServerTime > 0.f ? FMath::Max(0.f, PhaseEndServerTime - GetServerWorldTimeSeconds()) : 0.f;
}
