// FallNight playtest: sound playback with the Lyra sound waves in /Game/FallNight/Audio/Lyra.
// Everything here is cosmetic and runs on each machine; gameplay events reach every machine through
// the existing multicasts (shots), replicated movement (footsteps) and client RPCs (hit markers).

#pragma once

#include "CoreMinimal.h"
#include "FNSettings.h"

class UWorld;
class USoundBase;
class USoundAttenuation;
class UAudioComponent;

namespace FNAudio
{
	enum class ERange : uint8
	{
		ShotNear,     // full gunshot, heard to ~150 m
		ShotFar,      // distant layer, heard to ~480 m
		Footstep,     // ~30 m
		Impact,       // ~40 m
		Whiz          // ~15 m
	};

	/** Random variant of <Dir>/<Prefix>_NN (NN from First to First+Count-1). */
	FALLNIGHT_API USoundBase* Pick(const TCHAR* Dir, const TCHAR* Prefix, int32 Count, int32 First = 1);
	FALLNIGHT_API USoundAttenuation* Attenuation(ERange Range);

	FALLNIGHT_API void PlayAt(UWorld* World, USoundBase* Sound, const FVector& Location, ERange Range, float Volume = 1.f, float Pitch = 1.f);
	FALLNIGHT_API void Play2D(UWorld* World, USoundBase* Sound, float Volume = 1.f, float Pitch = 1.f, EFNVolume Category = EFNVolume::Effects);
	/** Player volume (master x category) from the settings. */
	FALLNIGHT_API float Vol(EFNVolume Category);
	/** Looping 2D sound (ambience, music); the caller owns it and updates its volume. */
	FALLNIGHT_API UAudioComponent* Loop2D(UWorld* World, const TCHAR* Path, float Volume, EFNVolume Category, float Pitch = 1.f);

	enum class EStinger : uint8 { CountdownTick, MatchStart, ZoneWarning, ZoneShrink, Victory, Defeat, Pickup };
	FALLNIGHT_API void Stinger(UWorld* World, EStinger Kind);

	FALLNIGHT_API void Shot(UWorld* World, FName WeaponId, const FVector& Location, bool bLocalShooter);
	FALLNIGHT_API void DryFire(UWorld* World, FName WeaponId);
	FALLNIGHT_API void Reload(UWorld* World, FName WeaponId, const FVector& Location, bool bClipIn);
	FALLNIGHT_API void Footstep(UWorld* World, const FVector& Location, bool bLeft, float Volume, bool bSoftGround = false);
	/** Test counters per world: 0 = gunshots, 1 = footsteps (played on this machine). */
	FALLNIGHT_API int32 GetCount(UWorld* World, int32 Kind);
	FALLNIGHT_API void Land(UWorld* World, const FVector& Location, float Volume);
	FALLNIGHT_API void Impact(UWorld* World, const FVector& Location, bool bHitPlayer);
	/** Medkit / shield cell: uses the Fab sounds when present (Docs/Lyd_Fab_plan.md), Lyra foley until then. */
	FALLNIGHT_API void UseItem(UWorld* World, bool bMedkit, const FVector& Location);
	FALLNIGHT_API void HitConfirm(UWorld* World, bool bHeadshot, bool bKill);
	FALLNIGHT_API void WhizBy(UWorld* World, const FVector& Location);
	FALLNIGHT_API void UIClick(UWorld* World, bool bSelect);

	// Radio (The Last Transmission). Uses /Game/FallNight/Audio/Radio when imported, Lyra sounds until then.
	/** A transmission arrives (everyone, 2D). */
	FALLNIGHT_API void RadioIncoming(UWorld* World);
	/** Key-down burst at a transmitter that is sending (3D, heard nearby). */
	FALLNIGHT_API void RadioTransmit(UWorld* World, const FVector& Location);
	/** Panel open / close crackle (local). */
	FALLNIGHT_API void RadioPanel(UWorld* World, bool bOpen);
}
