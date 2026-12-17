#include "FNRadio.h"

#include "FNRadioTransmitter.h"
#include "FNCharacter.h"
#include "FNGameState.h"
#include "FNPlayerState.h"
#include "FNLootChest.h"
#include "FNHudWidget.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

DEFINE_LOG_CATEGORY_STATIC(LogFNRadio, Log, All);

namespace FNRadio
{
	// ---------------------------------------------------------------- tables
	// Ids are the array index and go over the network: append only, never reorder.

	static const FMessageDef Messages[] = {
		{ TEXT("Movement detected near {0}."),                       TEXT("Bevegelse observert ved {0}."),          EPlaceKind::Poi },
		{ TEXT("Supply transmission received near {0}."),           TEXT("Forsyningssignal mottatt ved {0}."),     EPlaceKind::Poi },
		{ TEXT("Unknown survivor requesting assistance near {0}."), TEXT("Ukjent overlevende ber om hjelp ved {0}."), EPlaceKind::Poi },
		{ TEXT("Unusual activity detected in the {0}."),            TEXT("Uvanlig aktivitet i {0}."),              EPlaceKind::Sector },
		{ TEXT("Gunfire reported near {0}."),                       TEXT("Skudd meldt ved {0}."),                  EPlaceKind::Poi },
		{ TEXT("All quiet near {0}."),                              TEXT("Alt rolig ved {0}."),                    EPlaceKind::Poi },
	};

	// Centres from Saved/Playtest/island/island2.py (metres, X north, Y east) x 100.
	static const FPlaceDef Places[] = {
		{ TEXT("the lighthouse"),     TEXT("Fyret"),          TEXT("LIGHTHOUSE"), TEXT("FYRET"),        EPlaceKind::Poi, FVector2D(-23600.f, 22400.f), 6000.f },
		{ TEXT("the harbour"),        TEXT("Havna"),          TEXT("HARBOUR"),    TEXT("HAVNA"),        EPlaceKind::Poi, FVector2D(17020.f, 17020.f),  6000.f },
		{ TEXT("the factory"),        TEXT("Fabrikken"),      TEXT("FACTORY"),    TEXT("FABRIKKEN"),    EPlaceKind::Poi, FVector2D(0.f, 0.f),          7000.f },
		{ TEXT("the mast"),           TEXT("Masta"),          TEXT("MAST"),       TEXT("MASTA"),        EPlaceKind::Poi, FVector2D(11800.f, -22800.f), 4500.f },
		{ TEXT("the camp"),           TEXT("Leiren"),         TEXT("CAMP"),       TEXT("LEIREN"),       EPlaceKind::Poi, FVector2D(-2500.f, -23600.f), 6500.f },
		{ TEXT("the tank farm"),      TEXT("Tankanlegget"),   TEXT("TANK FARM"),  TEXT("TANKANLEGGET"), EPlaceKind::Poi, FVector2D(-20400.f, 1800.f),  6000.f },
		{ TEXT("the village"),        TEXT("Bygda"),          TEXT("VILLAGE"),    TEXT("BYGDA"),        EPlaceKind::Poi, FVector2D(20600.f, -7800.f),  7500.f },
		{ TEXT("northern sector"),    TEXT("nordlig sektor"), TEXT("NORTH"),      TEXT("NORD"),         EPlaceKind::Sector, FVector2D::ZeroVector,      0.f },
		{ TEXT("southern sector"),    TEXT("sørlig sektor"),  TEXT("SOUTH"),      TEXT("SØR"),          EPlaceKind::Sector, FVector2D::ZeroVector,      0.f },
		{ TEXT("eastern sector"),     TEXT("østlig sektor"),  TEXT("EAST"),       TEXT("ØST"),          EPlaceKind::Sector, FVector2D::ZeroVector,      0.f },
		{ TEXT("western sector"),     TEXT("vestlig sektor"), TEXT("WEST"),       TEXT("VEST"),         EPlaceKind::Sector, FVector2D::ZeroVector,      0.f },
	};
	static constexpr int32 FirstSector = 7;

	// Next to each POI, a few metres towards the island centre from its landmark; SpawnTransmitters
	// searches around this point for flat, free ground at the POI's height.
	static const FAnchorDef Anchors[] = {
		{ TEXT("Mast"),       FVector2D(114.f, -236.f),   28.0f, 3 },
		{ TEXT("Lighthouse"), FVector2D(-226.f, 214.f),   24.0f, 0 },
		{ TEXT("Harbour"),    FVector2D(154.6f, 154.6f),   2.4f, 1 },
		{ TEXT("Camp"),       FVector2D(-37.f, -228.f),   18.0f, 4 },
		{ TEXT("TankFarm"),   FVector2D(-190.f, 6.f),      5.0f, 5 },
	};

	int32 NumMessages() { return UE_ARRAY_COUNT(Messages); }
	const FMessageDef* GetMessage(int32 Id) { return Id >= 0 && Id < NumMessages() ? &Messages[Id] : nullptr; }
	int32 NumPlaces() { return UE_ARRAY_COUNT(Places); }
	const FPlaceDef* GetPlace(int32 Id) { return Id >= 0 && Id < NumPlaces() ? &Places[Id] : nullptr; }
	int32 NumAnchors() { return UE_ARRAY_COUNT(Anchors); }
	const FAnchorDef* GetAnchor(int32 Id) { return Id >= 0 && Id < NumAnchors() ? &Anchors[Id] : nullptr; }

	bool IsValidPair(int32 MessageId, int32 PlaceId)
	{
		const FMessageDef* M = GetMessage(MessageId);
		const FPlaceDef* P = GetPlace(PlaceId);
		return M && P && M->PlaceKind == P->Kind;
	}

	FString FormatMessage(int32 MessageId, int32 PlaceId)
	{
		const FMessageDef* M = GetMessage(MessageId);
		const FPlaceDef* P = GetPlace(PlaceId);
		if (!M || !P)
		{
			return FString();
		}
		FString S = FNLoc(M->En, M->No);
		return S.Replace(TEXT("{0}"), *FNLoc(P->En, P->No));
	}

	FString TemplateLabel(int32 MessageId)
	{
		const FMessageDef* M = GetMessage(MessageId);
		return M ? FNLoc(M->En, M->No).Replace(TEXT("{0}."), TEXT("…")).Replace(TEXT("{0}"), TEXT("…")) : FString();
	}

	FString PlaceLabel(int32 PlaceId)
	{
		const FPlaceDef* P = GetPlace(PlaceId);
		return P ? FNLoc(P->ShortEn, P->ShortNo) : FString();
	}

	FString ResultText(EFNRadioResult Result)
	{
		switch (Result)
		{
		case EFNRadioResult::Sent:                return FNLoc(TEXT("TRANSMITTED"), TEXT("SENDT"));
		case EFNRadioResult::NotInMatch:          return FNLoc(TEXT("NO CARRIER - the network is down outside a match"), TEXT("INGEN BÆREBØLGE - nettet er nede utenfor kamp"));
		case EFNRadioResult::NotAlive:            return FNLoc(TEXT("You cannot transmit now"), TEXT("Du kan ikke sende nå"));
		case EFNRadioResult::Deploying:           return FNLoc(TEXT("Land first"), TEXT("Land først"));
		case EFNRadioResult::TooFar:              return FNLoc(TEXT("Too far from the transmitter"), TEXT("For langt unna senderen"));
		case EFNRadioResult::InvalidMessage:      return FNLoc(TEXT("Invalid message"), TEXT("Ugyldig melding"));
		case EFNRadioResult::PlayerCooldown:      return FNLoc(TEXT("Your set is recharging"), TEXT("Sambandet ditt lades"));
		case EFNRadioResult::NoUsesLeft:          return FNLoc(TEXT("No transmissions left this match"), TEXT("Ingen sendinger igjen denne kampen"));
		case EFNRadioResult::TransmitterCooldown: return FNLoc(TEXT("Transmitter overheated - wait"), TEXT("Senderen er overopphetet - vent"));
		case EFNRadioResult::NetworkBusy:         return FNLoc(TEXT("Channel busy - try again"), TEXT("Kanalen er opptatt - prøv igjen"));
		default:                                  return FString();
		}
	}

	int32 FindPoiAt(const FVector& WorldLoc)
	{
		int32 Best = INDEX_NONE;
		float BestD = TNumericLimits<float>::Max();
		for (int32 i = 0; i < NumPlaces(); ++i)
		{
			const FPlaceDef& P = Places[i];
			if (P.Kind != EPlaceKind::Poi)
			{
				continue;
			}
			const float D = FVector2D::Distance(FVector2D(WorldLoc.X, WorldLoc.Y), P.Center);
			if (D <= P.Radius && D < BestD)
			{
				BestD = D;
				Best = i;
			}
		}
		return Best;
	}

	int32 SectorAt(const FVector& WorldLoc)
	{
		// X is north, Y is east.
		if (FMath::Abs(WorldLoc.X) >= FMath::Abs(WorldLoc.Y))
		{
			return WorldLoc.X >= 0.f ? FirstSector + 0 : FirstSector + 1;
		}
		return WorldLoc.Y >= 0.f ? FirstSector + 2 : FirstSector + 3;
	}

	// ---------------------------------------------------------------- server helpers

	static AFNGameState* GetGS(UWorld* World)
	{
		return World ? World->GetGameState<AFNGameState>() : nullptr;
	}

	/** Flat, free ground for a transmitter near a point at about the given height (cm): room for the plinth, flat under
	 *  all four corners, and a free standing spot in front of the radio face (which looks towards the island centre). */
	static bool FindGroundSpot(UWorld* World, const FVector2D& Center, float PadZ, float MaxRadius, FRandomStream& Stream, FVector& Out)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FNRadioPlace), false);
		const FCollisionObjectQueryParams Statics(ECC_WorldStatic);
		auto Ground = [&](const FVector2D& P, FHitResult& Hit)
		{
			const FVector Top(P.X, P.Y, PadZ + 4000.f);
			return World->LineTraceSingleByObjectType(Hit, Top, Top - FVector(0.f, 0.f, 8000.f), Statics, Q);
		};
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float ZTolerance = Pass == 0 ? 300.f : 1500.f;
			for (float R = 0.f; R <= MaxRadius; R += 150.f)
			{
				const int32 Steps = R <= 0.f ? 1 : FMath::Max(8, FMath::RoundToInt(2.f * PI * R / 150.f));
				const float Start = Stream.FRandRange(0.f, 2.f * PI);
				for (int32 k = 0; k < Steps; ++k)
				{
					const float A = Start + 2.f * PI * k / Steps;
					const FVector2D P(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R);
					FHitResult Hit;
					if (!Ground(P, Hit) || Hit.ImpactNormal.Z < 0.9f || FMath::Abs(Hit.ImpactPoint.Z - PadZ) > ZTolerance || Hit.ImpactPoint.Z < 50.f)
					{
						continue;   // a roof, a slope, or the sea
					}
					const FVector2D Fwd = (-P).GetSafeNormal();
					const FVector2D Side(-Fwd.Y, Fwd.X);
					bool bFlat = true;
					for (const FVector2D& C : { P + Fwd * 70.f + Side * 80.f, P + Fwd * 70.f - Side * 80.f, P - Fwd * 70.f + Side * 80.f, P - Fwd * 70.f - Side * 80.f, P + Fwd * 170.f })
					{
						FHitResult H;
						bFlat &= Ground(C, H) && FMath::Abs(H.ImpactPoint.Z - Hit.ImpactPoint.Z) < 35.f;
					}
					if (!bFlat)
					{
						continue;
					}
					const FQuat Rot = FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X)), 0.f).Quaternion();
					// The cabinet with its hood and antenna, then the spot where a player stands to use it.
					if (World->OverlapAnyTestByObjectType(Hit.ImpactPoint + FVector(0.f, 0.f, 130.f), Rot, Statics, FCollisionShape::MakeBox(FVector(75.f, 90.f, 110.f)), Q)
						|| World->OverlapAnyTestByObjectType(Hit.ImpactPoint + FVector(Fwd.X, Fwd.Y, 0.f) * 160.f + FVector(0.f, 0.f, 110.f), Rot, Statics, FCollisionShape::MakeBox(FVector(60.f, 80.f, 95.f)), Q)
						// ... and room behind that player for the third-person camera.
						|| World->OverlapAnyTestByObjectType(Hit.ImpactPoint + FVector(Fwd.X, Fwd.Y, 0.f) * 380.f + FVector(0.f, 0.f, 170.f), Rot, Statics, FCollisionShape::MakeBox(FVector(120.f, 70.f, 60.f)), Q))
					{
						continue;   // a wall, a crate or a vehicle in the way
					}
					Out = Hit.ImpactPoint;
					return true;
				}
			}
		}
		return false;
	}

	void SpawnTransmitters(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			return;
		}
		for (TActorIterator<AFNRadioTransmitter> It(World); It; ++It)
		{
			return;   // already there (placed by hand or spawned earlier)
		}
		FRandomStream Stream(1729);   // same spots every session
		for (int32 i = 0; i < NumAnchors(); ++i)
		{
			const FAnchorDef& A = Anchors[i];
			const FVector2D C = A.Loc * 100.f;
			const float PadZ = A.PadZ * 100.f;
			FVector Spot;
			if (!FindGroundSpot(World, C, PadZ, 1800.f, Stream, Spot))
			{
				Spot = FVector(C.X, C.Y, PadZ);
				UE_LOG(LogFNRadio, Warning, TEXT("Radio: no free ground found near %s; placed at the anchor."), A.Id);
			}
			// Face the island centre.
			const FRotator Rot(0.f, FMath::RadiansToDegrees(FMath::Atan2(-Spot.Y, -Spot.X)), 0.f);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AFNRadioTransmitter* T = World->SpawnActor<AFNRadioTransmitter>(AFNRadioTransmitter::StaticClass(), Spot, Rot, SP))
			{
				T->AnchorIndex = static_cast<uint8>(i);
				UE_LOG(LogFNRadio, Display, TEXT("Radio: transmitter %d (%s) at %s"), i, A.Id, *Spot.ToCompactString());
			}
		}
	}

	void ResetForMatch(UWorld* World)
	{
		AFNGameState* GS = GetGS(World);
		if (!GS)
		{
			return;
		}
		for (TActorIterator<AFNRadioTransmitter> It(World); It; ++It)
		{
			It->ResetForMatch();
		}
		const AFNRadioTransmitter* Cfg = GetDefault<AFNRadioTransmitter>();
		const float Now = GS->GetServerWorldTimeSeconds();
		GS->RadioLastServerTime = -1000.f;
		GS->RadioGunfireTime = -1000.f;
		GS->RadioSuppliesThisMatch = 0;
		GS->RadioNextAutoTime = Now + Cfg->AutoReportFirstDelay;
		GS->RadioLog.Reset();
		GS->MulticastClearRadio();
	}

	void NoteGunfire(UWorld* World, const FVector& Location)
	{
		if (AFNGameState* GS = GetGS(World))
		{
			GS->RadioGunfireLoc = Location;
			GS->RadioGunfireTime = GS->GetServerWorldTimeSeconds();
		}
	}

	/** Sends one transmission from a transmitter to everyone. All checks are done by the caller. */
	static void Broadcast(AFNGameState* GS, AFNRadioTransmitter* T, int32 MessageId, int32 PlaceId, const TCHAR* Who)
	{
		const float Now = GS->GetServerWorldTimeSeconds();
		FVector Center;
		float Radius = 0.f;
		T->RegisterTransmission(Now, Center, Radius);
		GS->RadioLastServerTime = Now;
		GS->MulticastRadio(static_cast<uint8>(MessageId), static_cast<uint8>(PlaceId), T->AnchorIndex, Center, Radius);
		T->MulticastTransmitted();
		// The server log is the only place the sender is named (needed to debug playtests).
		UE_LOG(LogFNRadio, Display, TEXT("Radio: %s via %s: msg %d place %d \"%s\" (trace r=%.0f)"),
			Who, *T->GetName(), MessageId, PlaceId, *FormatMessage(MessageId, PlaceId), Radius);
	}

	EFNRadioResult PlayerTransmit(AController* Sender, AFNRadioTransmitter* Transmitter, int32 MessageId, int32 PlaceId, float& OutRetryServerTime)
	{
		OutRetryServerTime = 0.f;
		UWorld* World = Sender ? Sender->GetWorld() : nullptr;
		AFNGameState* GS = GetGS(World);
		if (!GS || GS->Phase != EFNMatchPhase::InProgress)
		{
			return EFNRadioResult::NotInMatch;
		}
		AFNPlayerState* PS = Sender->GetPlayerState<AFNPlayerState>();
		const AFNCharacter* Char = Cast<AFNCharacter>(Sender->GetPawn());
		if (!PS || !Char || Char->IsDead() || !PS->bAlive)
		{
			return EFNRadioResult::NotAlive;
		}
		if (Char->bDeploying)
		{
			return EFNRadioResult::Deploying;
		}
		const AFNRadioTransmitter* Cfg = GetDefault<AFNRadioTransmitter>();
		if (!IsValid(Transmitter) || FVector::Dist(Char->GetActorLocation(), Transmitter->GetInteractLocation()) > Cfg->UseRange)
		{
			return EFNRadioResult::TooFar;
		}
		if (!IsValidPair(MessageId, PlaceId))
		{
			return EFNRadioResult::InvalidMessage;
		}
		if (PS->RadioUses >= Cfg->MaxUsesPerPlayer)
		{
			return EFNRadioResult::NoUsesLeft;
		}
		const float Now = GS->GetServerWorldTimeSeconds();
		if (Now < PS->RadioNextServerTime)
		{
			OutRetryServerTime = PS->RadioNextServerTime;
			return EFNRadioResult::PlayerCooldown;
		}
		if (!Transmitter->IsReady(Now))
		{
			OutRetryServerTime = Transmitter->NextReadyServerTime;
			return EFNRadioResult::TransmitterCooldown;
		}
		if (Now - GS->RadioLastServerTime < Cfg->GlobalGapSeconds)
		{
			OutRetryServerTime = GS->RadioLastServerTime + Cfg->GlobalGapSeconds;
			return EFNRadioResult::NetworkBusy;
		}
		PS->RadioUses++;
		PS->RadioNextServerTime = Now + Cfg->PlayerCooldownSeconds;
		PS->ForceNetUpdate();
		Broadcast(GS, Transmitter, MessageId, PlaceId, *PS->GetPlayerName());
		return EFNRadioResult::Sent;
	}

	// ---------------------------------------------------------------- genuine automatic reports

	void TickNetwork(UWorld* World)
	{
		AFNGameState* GS = GetGS(World);
		if (!GS || GS->Phase != EFNMatchPhase::InProgress)
		{
			return;
		}
		const AFNRadioTransmitter* Cfg = GetDefault<AFNRadioTransmitter>();
		const float Now = GS->GetServerWorldTimeSeconds();
		if (Now < GS->RadioNextAutoTime)
		{
			return;
		}
		// Same rules as players: the channel must be free and a transmitter ready, so nothing gives the network away.
		TArray<AFNRadioTransmitter*> Ready;
		for (TActorIterator<AFNRadioTransmitter> It(World); It; ++It)
		{
			if (It->IsReady(Now))
			{
				Ready.Add(*It);
			}
		}
		if (Ready.Num() == 0 || Now - GS->RadioLastServerTime < Cfg->GlobalGapSeconds)
		{
			GS->RadioNextAutoTime = Now + 5.f;
			return;
		}

		TArray<FVector> Alive;
		for (TActorIterator<AFNCharacter> It(World); It; ++It)
		{
			if (!It->IsDead() && !It->bDeploying && It->GetController())
			{
				Alive.Add(It->GetActorLocation());
			}
		}
		TArray<int32> Occupied, Empty;
		for (int32 i = 0; i < NumPlaces(); ++i)
		{
			if (Places[i].Kind != EPlaceKind::Poi)
			{
				continue;
			}
			bool bSomeone = false;
			for (const FVector& L : Alive)
			{
				bSomeone |= FindPoiAt(L) == i;
			}
			(bSomeone ? Occupied : Empty).Add(i);
		}

		int32 Msg = INDEX_NONE, Place = INDEX_NONE;
		const float Roll = FMath::FRand();
		const int32 GunPoi = Now - GS->RadioGunfireTime < 25.f ? FindPoiAt(GS->RadioGunfireLoc) : INDEX_NONE;
		if (GunPoi != INDEX_NONE && Roll < 0.5f)
		{
			Msg = 4; Place = GunPoi;
		}
		else if (Roll < 0.7f && GS->RadioSuppliesThisMatch < 2 && Empty.Num() > 0)
		{
			// A real supply cache: the message is true, so following the radio can pay off.
			const int32 P = Empty[FMath::RandRange(0, Empty.Num() - 1)];
			// Any flat, free ground in the inner half of the place (roofs included; they are reachable on Sildholmen).
			FRandomStream Stream(FMath::Rand());
			FVector Found;
			bool bFound = false;
			{
				FCollisionQueryParams Q(SCENE_QUERY_STAT(FNRadioSupply), false);
				for (int32 Try = 0; Try < 24 && !bFound; ++Try)
				{
					const float A = Stream.FRandRange(0.f, 2.f * PI);
					const float R = Stream.FRandRange(0.f, Places[P].Radius * 0.5f);
					const FVector Top(Places[P].Center.X + FMath::Cos(A) * R, Places[P].Center.Y + FMath::Sin(A) * R, 20000.f);
					FHitResult Hit;
					if (World->LineTraceSingleByObjectType(Hit, Top, Top - FVector(0, 0, 30000.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q)
						&& Hit.ImpactNormal.Z > 0.9f && Hit.ImpactPoint.Z > 50.f
						&& !World->OverlapAnyTestByObjectType(Hit.ImpactPoint + FVector(0, 0, 60.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(FVector(80.f, 60.f, 45.f)), Q))
					{
						Found = Hit.ImpactPoint;
						bFound = true;
					}
				}
			}
			if (bFound)
			{
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AFNLootChest* Chest = World->SpawnActor<AFNLootChest>(AFNLootChest::StaticClass(), Found + FVector(0, 0, 1.f), FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), SP))
				{
					Chest->Seed = Stream.RandHelper(INT32_MAX);
					GS->RadioSuppliesThisMatch++;
					Msg = 1; Place = P;
					UE_LOG(LogFNRadio, Display, TEXT("Radio: network supply cache at %s"), *Found.ToCompactString());
				}
			}
		}
		if (Msg == INDEX_NONE)
		{
			const float R2 = FMath::FRand();
			if (Occupied.Num() > 0 && R2 < 0.55f)
			{
				Msg = FMath::FRand() < 0.7f ? 0 : 2;
				Place = Occupied[FMath::RandRange(0, Occupied.Num() - 1)];
			}
			else if (Alive.Num() > 0 && R2 < 0.8f)
			{
				Msg = 3;
				Place = SectorAt(Alive[FMath::RandRange(0, Alive.Num() - 1)]);
			}
			else if (Empty.Num() > 0)
			{
				Msg = 5;
				Place = Empty[FMath::RandRange(0, Empty.Num() - 1)];
			}
		}
		GS->RadioNextAutoTime = Now + FMath::FRandRange(Cfg->AutoReportMinSeconds, Cfg->AutoReportMaxSeconds);
		if (IsValidPair(Msg, Place))
		{
			Broadcast(GS, Ready[FMath::RandRange(0, Ready.Num() - 1)], Msg, Place, TEXT("NETWORK"));
		}
	}
}
