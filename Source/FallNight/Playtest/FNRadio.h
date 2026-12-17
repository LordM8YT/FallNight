// FallNight: "The Last Transmission". The old coastal radio network on Sildholmen.
//
// Players use radio transmitters (AFNRadioTransmitter) to broadcast short predefined reports about a place on the
// island. Nothing checks whether a report is true, and the network itself also sends genuine automatic reports in
// exactly the same format, so a message can be real information or a deliberate lie.
//
// Everything is server authoritative. A client only asks to send (message id + place id); the server validates the
// match phase, the sender, the distance, the ids and every cooldown, then multicasts ids only. Each client builds
// the text in its own language. See Docs/The_Last_Transmission.md.
//
// Adding a message: append a row to Messages[] in FNRadio.cpp (never reorder, ids are the array index).

#pragma once

#include "CoreMinimal.h"

class UWorld;
class AController;
class AFNRadioTransmitter;
class AFNGameState;

/** Why the server accepted or refused a transmission (sent back to the sender). */
enum class EFNRadioResult : uint8
{
	Sent,
	NotInMatch,        // lobby, countdown or end screen
	NotAlive,          // dead, waiting for a respawn, spectating
	Deploying,         // still in the sky drop
	TooFar,
	InvalidMessage,    // unknown ids, or a template / place combination that does not exist
	PlayerCooldown,
	NoUsesLeft,
	TransmitterCooldown,
	NetworkBusy,       // another transmission went out a moment ago
	Count
};

namespace FNRadio
{
	enum class EPlaceKind : uint8 { Poi, Sector };

	struct FMessageDef
	{
		const TCHAR* En;          // "{0}" is replaced by the place name
		const TCHAR* No;
		EPlaceKind PlaceKind;
	};

	struct FPlaceDef
	{
		const TCHAR* En;          // as used inside a sentence: "the lighthouse"
		const TCHAR* No;
		const TCHAR* ShortEn;     // panel and map label: "LIGHTHOUSE"
		const TCHAR* ShortNo;
		EPlaceKind Kind;
		FVector2D Center;         // world cm (X north, Y east); sectors: unused
		float Radius;             // cm; a player inside counts as "near" this place
	};

	/** Where the transmitters stand. Metres in island coordinates (= world X/Y in m), PadZ = the POI ground height. */
	struct FAnchorDef
	{
		const TCHAR* Id;
		FVector2D Loc;
		float PadZ;
		int32 Place;              // index into the place table, for logs and the panel title
	};

	FALLNIGHT_API int32 NumMessages();
	FALLNIGHT_API const FMessageDef* GetMessage(int32 Id);
	FALLNIGHT_API int32 NumPlaces();
	FALLNIGHT_API const FPlaceDef* GetPlace(int32 Id);
	FALLNIGHT_API int32 NumAnchors();
	FALLNIGHT_API const FAnchorDef* GetAnchor(int32 Id);

	/** The template exists, the place exists and the place is of the kind the template needs. */
	FALLNIGHT_API bool IsValidPair(int32 MessageId, int32 PlaceId);
	/** Finished sentence in the local language. */
	FALLNIGHT_API FString FormatMessage(int32 MessageId, int32 PlaceId);
	FALLNIGHT_API FString PlaceLabel(int32 PlaceId);
	/** Template with "..." for the place, for the panel's list. */
	FALLNIGHT_API FString TemplateLabel(int32 MessageId);
	FALLNIGHT_API FString ResultText(EFNRadioResult Result);

	/** Point of interest a world location is near (within its radius), or INDEX_NONE. */
	FALLNIGHT_API int32 FindPoiAt(const FVector& WorldLoc);
	/** North / south / east / west sector id for a world location. */
	FALLNIGHT_API int32 SectorAt(const FVector& WorldLoc);

	// ---- Server ----

	/** Spawns one transmitter per anchor (once per map load; they survive every round). */
	FALLNIGHT_API void SpawnTransmitters(UWorld* World);
	/** New match: transmitters ready, heat cleared, log cleared on every machine, first automatic report scheduled. */
	FALLNIGHT_API void ResetForMatch(UWorld* World);
	/** Called once a second while a match runs: genuine automatic reports. */
	FALLNIGHT_API void TickNetwork(UWorld* World);
	/** A shot was fired on the server (feeds the genuine "gunfire" reports). */
	FALLNIGHT_API void NoteGunfire(UWorld* World, const FVector& Location);

	/** Validates and sends a player's transmission. Sender is the player's controller. */
	FALLNIGHT_API EFNRadioResult PlayerTransmit(AController* Sender, AFNRadioTransmitter* Transmitter, int32 MessageId, int32 PlaceId, float& OutRetryServerTime);
}
