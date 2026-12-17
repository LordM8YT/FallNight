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
class UTextRenderComponent;
class UAudioComponent;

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
	UPROPERTY(ReplicatedUsing=OnRep_Anchor) uint8 AnchorIndex = 0;
	/** Server time when this transmitter is ready again. */
	UPROPERTY(Replicated) float NextReadyServerTime = 0.f;
	/** Server times of recent transmissions from here (signal heat). Public information: everyone sees the traces. */
	UPROPERTY(Replicated) TArray<float> RecentTransmissions;

	bool IsReady(float ServerNow) const { return ServerNow >= NextReadyServerTime; }
	/** Transmissions from here within the heat window (the next one is traced more precisely). */
	int32 GetHeat(float ServerNow) const;
	/** Panel title, e.g. "TRANSMITTER · LIGHTHOUSE". */
	FString GetDisplayName() const;
	/** Point where players look at and the use distance is measured from (the radio face). */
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
	UFUNCTION() void OnRep_Anchor();
	void UpdateLabel();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	/** Aviation-style red beacon on the antenna tip: makes transmitters findable across the island during a match. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BeaconMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Beacon;
	/** Status light behind the dial window: green ready, amber recharging, white flicker while transmitting. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> DialLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> StatusMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LabelPlate;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeaconMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StatusMID;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Hum;

	float BlinkTime = 0.f;
	float TransmitFlashUntil = 0.f;
	bool bCustomMesh = false;
};
