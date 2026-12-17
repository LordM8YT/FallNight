// FallNight: a radio transmitter of the old coastal network (The Last Transmission, see FNRadio.h).
// Spawned by the game mode at fixed spots on Sildholmen and kept for the whole session; its state is reset per match.
// Players press Interact (E) next to it to open the radio panel. All rules are checked on the server (FNRadio).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FNRadioTransmitter.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UCLASS(Config=Game)
class FALLNIGHT_API AFNRadioTransmitter : public AActor
{
	GENERATED_BODY()

public:
	AFNRadioTransmitter();

	// ---- Tuning ([/Script/FallNight.FNRadioTransmitter] in DefaultGame.ini). Read from the class default object. ----
	/** Seconds before the same player can transmit again. */
	UPROPERTY(Config) float PlayerCooldownSeconds = 60.f;
	/** Transmissions per player per match. */
	UPROPERTY(Config) int32 MaxUsesPerPlayer = 3;
	/** Seconds before the same transmitter can be used again (by anyone, including the network). */
	UPROPERTY(Config) float TransmitterCooldownSeconds = 30.f;
	/** Minimum seconds between any two transmissions on the island. */
	UPROPERTY(Config) float GlobalGapSeconds = 10.f;
	/** Genuine automatic reports: random gap between them. */
	UPROPERTY(Config) float AutoReportMinSeconds = 90.f;
	UPROPERTY(Config) float AutoReportMaxSeconds = 120.f;
	/** First automatic report this long after the match starts (sky drop first). */
	UPROPERTY(Config) float AutoReportFirstDelay = 75.f;
	/** Signal tracking: how long the map shows the origin estimate, and the window in which repeated use adds heat. */
	UPROPERTY(Config) float TraceShowSeconds = 45.f;
	UPROPERTY(Config) float HeatWindowSeconds = 180.f;
	/** Origin circle radius (cm) for heat 1, 2 and 3+. */
	UPROPERTY(Config) float TraceRadius1 = 12000.f;
	UPROPERTY(Config) float TraceRadius2 = 6000.f;
	UPROPERTY(Config) float TraceRadius3 = 1500.f;
	/** Max distance (cm) between player and transmitter to transmit; a bit more than the interact range for lag. */
	UPROPERTY(Config) float UseRange = 450.f;

	/** Index into FNRadio's anchor table. */
	UPROPERTY(Replicated) uint8 AnchorIndex = 0;
	/** Server time when this transmitter is ready again. */
	UPROPERTY(Replicated) float NextReadyServerTime = 0.f;

	bool IsReady(float ServerNow) const { return ServerNow >= NextReadyServerTime; }
	/** Panel title, e.g. "SENDER · LIGHTHOUSE". */
	FString GetDisplayName() const;
	/** Point where players look and the interact distance is measured from. */
	FVector GetInteractLocation() const;

	// ---- Server ----
	void ResetForMatch();
	/** Marks a transmission now: cooldown, heat, and the origin estimate other players see (centre and radius in cm). */
	void RegisterTransmission(float ServerNow, FVector& OutTraceCenter, float& OutTraceRadius);

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Plays the "transmitting" effect at this transmitter on every machine. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastTransmitted();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Cabinet;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Antenna;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LampMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LampMID;

	/** Server: times of recent transmissions from here (signal heat). */
	TArray<float> RecentTransmissions;
	float BlinkTime = 0.f;
	float TransmitFlashUntil = 0.f;
};
