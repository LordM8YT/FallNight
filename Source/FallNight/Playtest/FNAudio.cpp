#include "FNAudio.h"

#include "FNSettings.h"
#include "Components/AudioComponent.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/Package.h"

namespace FNAudio
{
	static const TCHAR* Root = TEXT("/Game/FallNight/Audio/Lyra");

	static TMap<TWeakObjectPtr<UWorld>, TArray<int32>> Counts;
	static void Count(UWorld* World, int32 Kind)
	{
		TArray<int32>& C = Counts.FindOrAdd(World);
		C.SetNumZeroed(2);
		C[Kind]++;
	}

	int32 GetCount(UWorld* World, int32 Kind)
	{
		const TArray<int32>* C = Counts.Find(World);
		return C && C->IsValidIndex(Kind) ? (*C)[Kind] : 0;
	}


	USoundBase* Pick(const TCHAR* Dir, const TCHAR* Prefix, int32 Count, int32 First)
	{
		static TMap<FString, TArray<TObjectPtr<USoundBase>>> Cache;
		const FString Key = FString::Printf(TEXT("%s/%s"), Dir, Prefix);
		TArray<TObjectPtr<USoundBase>>* Found = Cache.Find(Key);
		if (!Found)
		{
			TArray<TObjectPtr<USoundBase>> List;
			for (int32 i = First; i < First + Count; ++i)
			{
				const FString Name = Count == 1 && First == 0 ? FString(Prefix) : FString::Printf(TEXT("%s_%02d"), Prefix, i);
				const FString Path = FString::Printf(TEXT("%s/%s/%s.%s"), Root, Dir, *Name, *Name);
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					S->AddToRoot();
					List.Add(S);
				}
			}
			if (List.Num() == 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("FNAudio: no sounds for %s"), *Key);
			}
			Found = &Cache.Add(Key, List);
		}
		return Found->Num() > 0 ? (*Found)[FMath::RandRange(0, Found->Num() - 1)].Get() : nullptr;
	}

	USoundAttenuation* Attenuation(ERange Range)
	{
		static TMap<uint8, TObjectPtr<USoundAttenuation>> Cache;
		if (TObjectPtr<USoundAttenuation>* A = Cache.Find(static_cast<uint8>(Range)))
		{
			return A->Get();
		}
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		A->AddToRoot();
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;
		S.AttenuationShape = EAttenuationShape::Sphere;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.bAttenuateWithLPF = true;
		float Inner = 300.f, Falloff = 3000.f;
		switch (Range)
		{
		case ERange::ShotNear: Inner = 1200.f; Falloff = 14000.f; break;
		case ERange::ShotFar:  Inner = 3000.f; Falloff = 45000.f; S.DistanceAlgorithm = EAttenuationDistanceModel::Linear; break;
		case ERange::Footstep: Inner = 250.f;  Falloff = 2800.f; break;
		case ERange::Impact:   Inner = 300.f;  Falloff = 3700.f; break;
		case ERange::Whiz:     Inner = 100.f;  Falloff = 1400.f; break;
		}
		S.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
		S.FalloffDistance = Falloff;
		S.LPFRadiusMin = Inner * 2.f;
		S.LPFRadiusMax = Inner + Falloff;
		Cache.Add(static_cast<uint8>(Range), A);
		return A;
	}

	void PlayAt(UWorld* World, USoundBase* Sound, const FVector& Location, ERange Range, float Volume, float Pitch)
	{
		if (World && Sound && World->GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySoundAtLocation(World, Sound, Location, FRotator::ZeroRotator, Volume * Vol(EFNVolume::Effects), Pitch, 0.f, Attenuation(Range));
		}
	}

	float Vol(EFNVolume Category)
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		return S ? S->GetVolume(Category) : 1.f;
	}

	void Play2D(UWorld* World, USoundBase* Sound, float Volume, float Pitch, EFNVolume Category)
	{
		if (World && Sound && World->GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::PlaySound2D(World, Sound, Volume * Vol(Category), Pitch);
		}
	}

	UAudioComponent* Loop2D(UWorld* World, const TCHAR* Path, float Volume, EFNVolume Category, float Pitch)
	{
		if (!World || World->GetNetMode() == NM_DedicatedServer)
		{
			return nullptr;
		}
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Sound)
		{
			UE_LOG(LogTemp, Warning, TEXT("FNAudio: missing loop %s"), Path);
			return nullptr;
		}
		UAudioComponent* C = UGameplayStatics::CreateSound2D(World, Sound, Volume * Vol(Category), Pitch, 0.f, nullptr, false, false);
		if (C)
		{
			C->bIsUISound = Category == EFNVolume::Music;
			C->Play(FMath::FRandRange(0.f, 20.f));
		}
		return C;
	}

	void Stinger(UWorld* World, EStinger Kind)
	{
		switch (Kind)
		{
		case EStinger::CountdownTick: Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_EndOfRound-Tick-01"), 1, 0), .7f, 1.f, EFNVolume::UI); break;
		case EStinger::MatchStart:    Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_Plyr_Spawn_01"), 1, 0), .8f, 1.f, EFNVolume::Effects); break;
		case EStinger::ZoneWarning:   Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_ControlPoint_CapturedByEnemy_01"), 1, 0), .7f, 1.f, EFNVolume::UI); break;
		case EStinger::ZoneShrink:    Play2D(World, Pick(TEXT("SFX"), TEXT("SFX_Chime_03A"), 1, 0), .6f, .8f, EFNVolume::UI); break;
		case EStinger::Victory:       Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_EndOfRound-Victory_01"), 1, 0), .9f, 1.f, EFNVolume::Music); break;
		case EStinger::Defeat:        Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_EndOfRound-Defeat_01"), 1, 0), .9f, 1.f, EFNVolume::Music); break;
		case EStinger::Pickup:        Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_PickUpWeapon_01"), 1, 0), .5f, 1.f, EFNVolume::Effects); break;
		}
	}

	void Shot(UWorld* World, FName WeaponId, const FVector& Location, bool bLocalShooter)
	{
		Count(World, 0);
		const float Var = FMath::FRandRange(0.96f, 1.04f);
		if (WeaponId == TEXT("Shotgun"))
		{
			PlayAt(World, Pick(TEXT("Weapons/Shotgun"), TEXT("Weapons_Shotgun_Punch"), 3), Location, ERange::ShotNear, 1.f, Var);
			PlayAt(World, Pick(TEXT("Weapons/Shotgun"), TEXT("Weapons_Shotgun_Noise-Exterior-Close"), 3), Location, ERange::ShotNear, .8f, Var);
			PlayAt(World, Pick(TEXT("Weapons/Shotgun"), TEXT("Weapons_Shotgun_Noise-Exterior-Far"), 2, 2), Location, ERange::ShotFar, .7f, Var);
		}
		else if (WeaponId == TEXT("Pistol") || WeaponId == TEXT("SMG"))
		{
			const float P = WeaponId == TEXT("SMG") ? 1.12f * Var : Var;
			PlayAt(World, Pick(TEXT("Weapons/Pistol"), TEXT("Weapons_Pistol_Punch-Close"), 4), Location, ERange::ShotNear, .9f, P);
			PlayAt(World, Pick(TEXT("Weapons/Pistol"), TEXT("Weapons_Pistol_Noise-Interior-Close"), 7), Location, ERange::ShotNear, .6f, P);
			PlayAt(World, Pick(TEXT("Weapons/Pistol"), TEXT("Weapons_Pistol_Punch-Far"), 5), Location, ERange::ShotFar, .55f, P);
		}
		else
		{
			// Rifle and bolt rifle (lower and heavier).
			const float P = WeaponId == TEXT("Sniper") ? .82f * Var : Var;
			PlayAt(World, Pick(TEXT("Weapons/Rifle"), TEXT("Weapons_Rifle_Punch-Close"), 22), Location, ERange::ShotNear, 1.f, P);
			PlayAt(World, Pick(TEXT("Weapons/Rifle"), TEXT("Weapons_Rifle_Noise-Exterior-Close"), 6), Location, ERange::ShotNear, .7f, P);
			PlayAt(World, Pick(TEXT("Weapons/Rifle"), TEXT("Weapons_Rifle_Noise-Exterior-Distant"), 6), Location, ERange::ShotFar, WeaponId == TEXT("Sniper") ? .9f : .65f, P);
		}
		if (bLocalShooter)
		{
			// A little mechanical click close to your own ears.
			Play2D(World, Pick(TEXT("Weapons/Rifle"), TEXT("Weapons_Rifle_Mech"), 7), .25f, Var);
		}
	}

	void DryFire(UWorld* World, FName WeaponId)
	{
		const TCHAR* Dir = WeaponId == TEXT("Shotgun") ? TEXT("Weapons/Shotgun") : (WeaponId == TEXT("Pistol") || WeaponId == TEXT("SMG") ? TEXT("Weapons/Pistol") : TEXT("Weapons/Rifle"));
		const TCHAR* Name = WeaponId == TEXT("Shotgun") ? TEXT("Weapons_Shotgun_DryFire") : (WeaponId == TEXT("Pistol") || WeaponId == TEXT("SMG") ? TEXT("Weapons_Pistol_DryFire") : TEXT("Weapons_Rifle_DryFire"));
		Play2D(World, Pick(Dir, Name, 1), .6f);
	}

	void Reload(UWorld* World, FName WeaponId, const FVector& Location, bool bClipIn)
	{
		const bool bPistol = WeaponId == TEXT("Pistol") || WeaponId == TEXT("SMG");
		const bool bShotgun = WeaponId == TEXT("Shotgun");
		const TCHAR* Dir = bShotgun ? TEXT("Weapons/Shotgun") : (bPistol ? TEXT("Weapons/Pistol") : TEXT("Weapons/Rifle"));
		const FString Name = FString::Printf(TEXT("Weapons_%s_%s"), bShotgun ? TEXT("Shotgun") : (bPistol ? TEXT("Pistol") : TEXT("Rifle")), bClipIn ? TEXT("ClipIn") : TEXT("ClipOut"));
		PlayAt(World, Pick(Dir, *Name, 1), Location, ERange::Footstep, .8f);
	}

	void Footstep(UWorld* World, const FVector& Location, bool bLeft, float Volume, bool bSoftGround)
	{
		Count(World, 1);
		if (bSoftGround)
		{
			PlayAt(World, Pick(TEXT("Movement"), bLeft ? TEXT("Movement_Footstep-Default_L") : TEXT("Movement_Footstep-Default_R"), 6), Location, ERange::Footstep, Volume * .9f, FMath::FRandRange(.9f, 1.f));
			return;
		}
		PlayAt(World, Pick(TEXT("Footsteps"), bLeft ? TEXT("Lyra_Plyr_Foot_L") : TEXT("Lyra_Plyr_Foot_R"), 6), Location, ERange::Footstep, Volume, FMath::FRandRange(.95f, 1.05f));
	}

	void Land(UWorld* World, const FVector& Location, float Volume)
	{
		PlayAt(World, Pick(TEXT("Footsteps"), TEXT("Lyra_Plyr_Land_Generic"), 4), Location, ERange::Footstep, Volume);
	}

	void Impact(UWorld* World, const FVector& Location, bool bHitPlayer)
	{
		if (bHitPlayer)
		{
			PlayAt(World, Pick(TEXT("Impacts"), TEXT("Lyra_Plyr_BulletImpact"), 6), Location, ERange::Impact, .8f);
		}
		else
		{
			PlayAt(World, Pick(TEXT("Impacts"), TEXT("Lyra_ImpactPlaster"), 10), Location, ERange::Impact, .55f);
		}
	}

	void UseItem(UWorld* World, bool bMedkit, const FVector& Location)
	{
		// Fab sounds once they exist (see Docs/Lyd_Fab_plan.md); Lyra foley until then.
		const TCHAR* Path = bMedkit
			? TEXT("/Game/FallNight/Audio/Items/A_FN_Medkit_01.A_FN_Medkit_01")
			: TEXT("/Game/FallNight/Audio/Items/A_FN_ShieldCell_01.A_FN_ShieldCell_01");
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			PlayAt(World, S, Location, ERange::Impact, .9f, FMath::FRandRange(.97f, 1.03f));
			return;
		}
		if (bMedkit)
		{
			PlayAt(World, Pick(TEXT("Movement"), TEXT("Movement_Foley-Step"), 9), Location, ERange::Impact, .55f, .85f);
		}
		else
		{
			PlayAt(World, Pick(TEXT("Movement"), TEXT("Movement_Foley-Loop"), 1), Location, ERange::Impact, .5f, 1.2f);
		}
	}

	void HitConfirm(UWorld* World, bool bHeadshot, bool bKill)	{
		if (bKill)
		{
			Play2D(World, Pick(TEXT("Impacts"), TEXT("Lyra_EnemyKilled"), 5), .8f);
		}
		else if (bHeadshot)
		{
			Play2D(World, Pick(TEXT("Impacts"), TEXT("Lyra_ImpactHeadshot"), 6), .7f);
		}
		else
		{
			Play2D(World, Pick(TEXT("Impacts"), TEXT("Lyra_Plyr_BulletImpact"), 6), .45f, 1.15f);
		}
	}

	void WhizBy(UWorld* World, const FVector& Location)
	{
		PlayAt(World, Pick(TEXT("WhizBys"), TEXT("sfx_AR_Whizbys_Oncoming_Close"), 4), Location, ERange::Whiz, .8f);
	}

	/** Own radio sound /Game/FallNight/Audio/Radio/<Name>, or nullptr when not imported yet. */
	static USoundBase* RadioSound(const TCHAR* Name)
	{
		static TMap<FString, TObjectPtr<USoundBase>> Cache;
		if (TObjectPtr<USoundBase>* Found = Cache.Find(Name))
		{
			return Found->Get();
		}
		USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/FallNight/Audio/Radio/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (S)
		{
			S->AddToRoot();
		}
		Cache.Add(Name, S);
		return S;
	}

	void RadioIncoming(UWorld* World)
	{
		if (USoundBase* S = RadioSound(TEXT("A_FN_Radio_Incoming")))
		{
			Play2D(World, S, .8f, 1.f, EFNVolume::Effects);
			return;
		}
		Play2D(World, Pick(TEXT("SFX"), TEXT("Lyra_ControlPoint_CapturedByEnemy_01"), 1, 0), .5f, 1.35f, EFNVolume::Effects);
	}

	void RadioTransmit(UWorld* World, const FVector& Location)
	{
		if (USoundBase* S = RadioSound(TEXT("A_FN_Radio_Transmit")))
		{
			PlayAt(World, S, Location, ERange::Impact, 1.f);
			return;
		}
		PlayAt(World, Pick(TEXT("SFX"), TEXT("SFX_Chime_03A"), 1, 0), Location, ERange::Impact, .8f, 1.5f);
	}

	void RadioPanel(UWorld* World, bool bOpen)
	{
		if (USoundBase* S = RadioSound(bOpen ? TEXT("A_FN_Radio_Open") : TEXT("A_FN_Radio_Close")))
		{
			Play2D(World, S, .7f, 1.f, EFNVolume::UI);
			return;
		}
		UIClick(World, bOpen);
	}

	void UIClick(UWorld* World, bool bSelect)
	{
		if (bSelect)
		{
			Play2D(World, Pick(TEXT("UI"), TEXT("Lyra_UI_MainMenu_Select"), 1, 0), .6f, 1.f, EFNVolume::UI);
		}
		else
		{
			Play2D(World, Pick(TEXT("UI"), TEXT("Lyra_UI_MainMenu_Highlight"), 2), .4f, 1.f, EFNVolume::UI);
		}
	}
}
