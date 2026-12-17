#include "FNRadioTransmitter.h"

#include "FNRadio.h"
#include "FNAudio.h"
#include "FNGameState.h"
#include "FNHudWidget.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor StatusReady(0.15f, 1.f, 0.3f);
	const FLinearColor StatusBusy(1.f, 0.45f, 0.05f);
	const FLinearColor StatusSend(1.f, 0.95f, 0.85f);
	const FLinearColor BeaconRed(1.f, 0.05f, 0.02f);

	// SM_FN_Radio_Meshy (Meshy, AI_Generated): 90 x 53 x 190 cm, pivot in its centre, radio face towards its +Y.
	// It is scaled and turned so the face looks along the actor's +X and it stands on the actor origin.
	constexpr float MeshScale = 1.15f;
	constexpr float MeshYaw = -90.f;
	const FVector FacePoint(45.f, 0.f, 135.f);      // radio face (use distance, prompt focus, hum)
	const FVector DialPoint(48.f, 0.f, 140.f);      // light spilling out of the dial window
	const FVector StatusPoint(33.f, 20.f, 150.f);   // small status lamp beside the dial
	const FVector LabelPoint(33.5f, 0.f, 164.f);    // the label plate under the hood
	const FVector AntennaTip(0.f, 0.f, 226.f);
}

AFNRadioTransmitter::AFNRadioTransmitter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;   // five actors, and the map and the panel need their state everywhere
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Referenced here so the cook picks the assets up.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RadioMesh(TEXT("/Game/FallNight/Radio/Meshy/model/StaticMeshes/SM_FN_Radio_Meshy.SM_FN_Radio_Meshy"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FallbackMesh(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Props/SM_Prop_Transformer_01.SM_Prop_Transformer_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<USoundBase> HumSound(TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Static_Loop.A_FN_Radio_Static_Loop"));
	static ConstructorHelpers::FObjectFinder<USoundBase> InSound(TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Incoming.A_FN_Radio_Incoming"));
	static ConstructorHelpers::FObjectFinder<USoundBase> TxSound(TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Transmit.A_FN_Radio_Transmit"));
	static ConstructorHelpers::FObjectFinder<USoundBase> OpenSound(TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Open.A_FN_Radio_Open"));
	static ConstructorHelpers::FObjectFinder<USoundBase> CloseSound(TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Close.A_FN_Radio_Close"));

	bCustomMesh = RadioMesh.Object != nullptr;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(bCustomMesh ? RadioMesh.Object : FallbackMesh.Object);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	if (bCustomMesh)
	{
		Body->SetRelativeScale3D(FVector(MeshScale));
		Body->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 95.f * MeshScale));
	}

	// Clean plate over the generated texture's label, so the stencil below reads.
	LabelPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LabelPlate"));
	LabelPlate->SetupAttachment(Root);
	LabelPlate->SetStaticMesh(CubeMesh.Object);
	LabelPlate->SetMaterial(0, ShapeMat.Object);
	LabelPlate->SetRelativeLocation(LabelPoint - FVector(0.8f, 0.f, 0.f));
	LabelPlate->SetRelativeScale3D(FVector(0.006f, 0.46f, 0.075f));
	LabelPlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LabelPlate->SetCastShadow(false);

	BeaconMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconMesh"));
	BeaconMesh->SetupAttachment(Root);
	BeaconMesh->SetStaticMesh(SphereMesh.Object);
	BeaconMesh->SetMaterial(0, ShapeMat.Object);
	BeaconMesh->SetRelativeScale3D(FVector(0.09f));
	BeaconMesh->SetRelativeLocation(AntennaTip);
	BeaconMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeaconMesh->SetCastShadow(false);

	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Root);
	Beacon->SetRelativeLocation(AntennaTip + FVector(0.f, 0.f, 8.f));
	Beacon->SetLightColor(BeaconRed);
	Beacon->SetAttenuationRadius(700.f);
	Beacon->SetCastShadows(false);
	Beacon->MaxDrawDistance = 30000.f;

	StatusMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatusMesh"));
	StatusMesh->SetupAttachment(Root);
	StatusMesh->SetStaticMesh(SphereMesh.Object);
	StatusMesh->SetMaterial(0, ShapeMat.Object);
	StatusMesh->SetRelativeScale3D(FVector(0.035f));
	StatusMesh->SetRelativeLocation(StatusPoint);
	StatusMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StatusMesh->SetCastShadow(false);

	DialLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DialLight"));
	DialLight->SetupAttachment(Root);
	DialLight->SetRelativeLocation(DialPoint);
	DialLight->SetAttenuationRadius(160.f);
	DialLight->SetCastShadows(false);
	DialLight->MaxDrawDistance = 5000.f;

	// Stencilled label on the white plate: the network's name and the post's place.
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(LabelPoint);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(4.2f);
	Label->SetTextRenderColor(FColor(28, 30, 34));
	Label->SetText(FText::FromString(TEXT("KYSTRADIO")));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCastShadow(false);
}

void AFNRadioTransmitter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNRadioTransmitter, AnchorIndex);
	DOREPLIFETIME(AFNRadioTransmitter, NextReadyServerTime);
	DOREPLIFETIME(AFNRadioTransmitter, RecentTransmissions);
}

void AFNRadioTransmitter::BeginPlay()
{
	Super::BeginPlay();
	UpdateLabel();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	BeaconMID = BeaconMesh->CreateDynamicMaterialInstance(0);
	StatusMID = StatusMesh->CreateDynamicMaterialInstance(0);
	if (UMaterialInstanceDynamic* PlateMID = LabelPlate->CreateDynamicMaterialInstance(0))
	{
		PlateMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.74f, 0.7f));
	}
	if (!bCustomMesh)
	{
		// Fallback prop is a different shape: keep the lights near its top.
		BeaconMesh->SetRelativeLocation(FVector(0.f, 0.f, 330.f));
		Beacon->SetRelativeLocation(FVector(0.f, 0.f, 340.f));
	}
	// Faint static hum near the set: you hear a transmitter before you see it (and hear someone using it).
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/FallNight/Audio/Radio/A_FN_Radio_Static_Loop.A_FN_Radio_Static_Loop"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Hum = UGameplayStatics::SpawnSoundAttached(S, Body, NAME_None, FacePoint, EAttachLocation::KeepRelativeOffset, false,
			0.35f * FNAudio::Vol(EFNVolume::Effects), 1.f, 0.f, FNAudio::Attenuation(FNAudio::ERange::Footstep), nullptr, false);
	}
}

void AFNRadioTransmitter::OnRep_Anchor()
{
	UpdateLabel();
}

void AFNRadioTransmitter::UpdateLabel()
{
	const FNRadio::FAnchorDef* A = FNRadio::GetAnchor(AnchorIndex);
	const FNRadio::FPlaceDef* P = A ? FNRadio::GetPlace(A->Place) : nullptr;
	// In-world signage is Norwegian on a Norwegian island, whatever the HUD language.
	Label->SetText(FText::FromString(P ? FString::Printf(TEXT("KYSTRADIO · %s"), P->ShortNo) : TEXT("KYSTRADIO")));
}

int32 AFNRadioTransmitter::GetHeat(float ServerNow) const
{
	const float Window = GetDefault<AFNRadioTransmitter>()->HeatWindowSeconds;
	int32 N = 0;
	for (float T : RecentTransmissions)
	{
		N += ServerNow - T <= Window ? 1 : 0;
	}
	return N;
}

FString AFNRadioTransmitter::GetDisplayName() const
{
	const FNRadio::FAnchorDef* A = FNRadio::GetAnchor(AnchorIndex);
	const FString Where = A ? FNRadio::PlaceLabel(A->Place) : FString();
	return FString::Printf(TEXT("%s · %s"), *FNLoc(TEXT("TRANSMITTER"), TEXT("SENDER")), *Where);
}

FVector AFNRadioTransmitter::GetInteractLocation() const
{
	return GetActorTransform().TransformPosition(FacePoint);
}

void AFNRadioTransmitter::ResetForMatch()
{
	NextReadyServerTime = 0.f;
	RecentTransmissions.Reset();
	ForceNetUpdate();
}

void AFNRadioTransmitter::RegisterTransmission(float ServerNow, FVector& OutTraceCenter, float& OutTraceRadius)
{
	const AFNRadioTransmitter* Cfg = GetDefault<AFNRadioTransmitter>();
	NextReadyServerTime = ServerNow + Cfg->TransmitterCooldownSeconds;
	RecentTransmissions.RemoveAll([&](float T) { return ServerNow - T > Cfg->HeatWindowSeconds; });
	RecentTransmissions.Add(ServerNow);
	const int32 Heat = RecentTransmissions.Num();

	// The more this transmitter is used, the tighter the estimate. The true spot is always inside the circle,
	// but not at its centre, so a single report never points straight at the sender.
	OutTraceRadius = Heat >= 3 ? Cfg->TraceRadius3 : (Heat == 2 ? Cfg->TraceRadius2 : Cfg->TraceRadius1);
	const float Offset = Heat >= 3 ? 0.f : FMath::FRandRange(0.25f, 0.6f) * OutTraceRadius;
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	OutTraceCenter = GetActorLocation() + FVector(FMath::Cos(Angle) * Offset, FMath::Sin(Angle) * Offset, 0.f);
	ForceNetUpdate();
}

void AFNRadioTransmitter::MulticastTransmitted_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer && GetWorld())
	{
		TransmitFlashUntil = GetWorld()->GetTimeSeconds() + 2.5f;
		FNAudio::RadioTransmit(GetWorld(), GetInteractLocation());
	}
}

void AFNRadioTransmitter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BlinkTime += DeltaSeconds;
	const UWorld* World = GetWorld();
	const AFNGameState* GS = World ? World->GetGameState<AFNGameState>() : nullptr;
	const bool bLive = GS && GS->Phase == EFNMatchPhase::InProgress;
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : 0.f;
	const bool bSending = World && World->GetTimeSeconds() < TransmitFlashUntil;

	// Beacon: slow aviation blink while the network is live, dark otherwise; fast strobe while transmitting.
	float B = 0.f;
	if (bSending)
	{
		B = FMath::Frac(BlinkTime * 6.f) < 0.5f ? 1.f : 0.f;
	}
	else if (bLive)
	{
		const float Ph = FMath::Frac(BlinkTime * 0.6f);
		B = Ph < 0.18f ? 1.f : FMath::Max(0.f, 1.f - (Ph - 0.18f) * 6.f) * 0.4f;
	}
	Beacon->SetIntensity(4000.f * B);
	if (BeaconMID)
	{
		BeaconMID->SetVectorParameterValue(TEXT("Color"), BeaconRed * FMath::Max(B * 3.f, 0.06f));
	}

	FLinearColor Col = StatusBusy;
	float L = 0.08f;
	if (bSending)
	{
		Col = StatusSend;
		L = FMath::Frac(BlinkTime * 9.f) < 0.5f ? 1.f : 0.2f;
	}
	else if (bLive && IsReady(Now))
	{
		Col = StatusReady;
		L = 0.8f + 0.2f * FMath::Sin(BlinkTime * 2.f);
	}
	else if (bLive)
	{
		Col = StatusBusy;
		L = FMath::Frac(BlinkTime * 0.8f) < 0.5f ? 1.f : 0.25f;
	}
	DialLight->SetLightColor(Col);
	DialLight->SetIntensity(220.f * L);
	if (StatusMID)
	{
		StatusMID->SetVectorParameterValue(TEXT("Color"), Col * FMath::Max(L * 2.f, 0.05f));
	}
	if (Hum)
	{
		Hum->SetVolumeMultiplier((bSending ? 1.f : 0.35f) * FNAudio::Vol(EFNVolume::Effects));
	}
}
