#include "FNRadioTransmitter.h"

#include "FNRadio.h"
#include "FNAudio.h"
#include "FNGameState.h"
#include "FNHudWidget.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor LampReady(0.1f, 1.f, 0.25f);
	const FLinearColor LampBusy(1.f, 0.08f, 0.03f);
	const FLinearColor LampIdle(1.f, 0.45f, 0.08f);
	const FLinearColor LampSend(1.f, 0.95f, 0.8f);
}

AFNRadioTransmitter::AFNRadioTransmitter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;   // few actors, and the map needs their state everywhere
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// v1 look: a weathered electrical cabinet (Synty) with a whip antenna and a status lamp on top.
	// Referenced here so the cook picks the meshes up.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CabinetMesh(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Props/SM_Prop_Transformer_01.SM_Prop_Transformer_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Cabinet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabinet"));
	Cabinet->SetupAttachment(Root);
	Cabinet->SetStaticMesh(CabinetMesh.Object);
	Cabinet->SetCollisionProfileName(TEXT("BlockAll"));

	float Top = 150.f;
	if (CabinetMesh.Object)
	{
		const FBox B = CabinetMesh.Object->GetBoundingBox();
		Top = B.Max.Z;
	}

	Antenna = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Antenna"));
	Antenna->SetupAttachment(Root);
	Antenna->SetStaticMesh(CylinderMesh.Object);
	Antenna->SetMaterial(0, ShapeMat.Object);
	// Engine cylinder: 100 cm tall, 100 cm across, pivot in the middle.
	Antenna->SetRelativeScale3D(FVector(0.04f, 0.04f, 3.2f));
	Antenna->SetRelativeLocation(FVector(0.f, 0.f, Top + 160.f));
	Antenna->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Antenna->SetCastShadow(false);

	LampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampMesh"));
	LampMesh->SetupAttachment(Root);
	LampMesh->SetStaticMesh(SphereMesh.Object);
	LampMesh->SetMaterial(0, ShapeMat.Object);
	LampMesh->SetRelativeScale3D(FVector(0.14f));
	LampMesh->SetRelativeLocation(FVector(0.f, 0.f, Top + 10.f));
	LampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampMesh->SetCastShadow(false);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Root);
	Lamp->SetRelativeLocation(FVector(0.f, 0.f, Top + 25.f));
	Lamp->SetIntensity(1500.f);
	Lamp->SetAttenuationRadius(450.f);
	Lamp->SetCastShadows(false);
	Lamp->MaxDrawDistance = 8000.f;
}

void AFNRadioTransmitter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNRadioTransmitter, AnchorIndex);
	DOREPLIFETIME(AFNRadioTransmitter, NextReadyServerTime);
}

void AFNRadioTransmitter::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	LampMID = LampMesh->CreateDynamicMaterialInstance(0);
	if (UMaterialInstanceDynamic* AntMID = Antenna->CreateDynamicMaterialInstance(0))
	{
		AntMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.05f, 0.05f));
	}
}

FString AFNRadioTransmitter::GetDisplayName() const
{
	const FNRadio::FAnchorDef* A = FNRadio::GetAnchor(AnchorIndex);
	const FString Where = A ? FNRadio::PlaceLabel(A->Place) : FString();
	return FString::Printf(TEXT("%s · %s"), *FNLoc(TEXT("TRANSMITTER"), TEXT("SENDER")), *Where);
}

FVector AFNRadioTransmitter::GetInteractLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 90.f);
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
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	const bool bLive = GS && GS->Phase == EFNMatchPhase::InProgress;
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : 0.f;

	FLinearColor Col = LampIdle;
	float Level = 0.25f;   // dim amber outside a match: the network is "asleep"
	if (GetWorld() && GetWorld()->GetTimeSeconds() < TransmitFlashUntil)
	{
		// Transmitting: fast white flicker.
		Col = LampSend;
		Level = FMath::Frac(BlinkTime * 7.f) < 0.5f ? 1.f : 0.15f;
	}
	else if (bLive && IsReady(Now))
	{
		Col = LampReady;
		Level = 0.75f + 0.25f * FMath::Sin(BlinkTime * 2.f);
	}
	else if (bLive)
	{
		Col = LampBusy;
		Level = FMath::Frac(BlinkTime * 0.8f) < 0.5f ? 1.f : 0.1f;
	}
	Lamp->SetLightColor(Col);
	Lamp->SetIntensity(1800.f * Level);
	if (LampMID)
	{
		LampMID->SetVectorParameterValue(TEXT("Color"), Col * FMath::Max(Level, 0.08f));
	}
}
