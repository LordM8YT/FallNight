#include "FNLootChest.h"

#include "FNAudio.h"
#include "FNPickup.h"
#include "FNTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AFNLootChest::AFNLootChest()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	SetNetUpdateFrequency(2.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Synty military crate (126 x 80 x 40 cm). Referenced here so the cook picks the meshes up.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Props/SM_Prop_Crate_01.SM_Prop_Crate_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LidMesh(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Props/SM_Prop_Crate_01_Lid.SM_Prop_Crate_01_Lid"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(BodyMesh.Object);
	Body->SetCollisionProfileName(TEXT("BlockAll"));

	// The lid's pivot is its hinge edge and it extends along +Y; the crate's back edge is at Y = -40, top at Z = 40.
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	Hinge->SetRelativeLocation(FVector(0.f, -40.f, 40.f));

	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
	Lid->SetupAttachment(Hinge);
	Lid->SetStaticMesh(LidMesh.Object);
	Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Glow->SetLightColor(FLinearColor(1.f, 0.72f, 0.25f));
	Glow->SetIntensity(2500.f);
	Glow->SetAttenuationRadius(320.f);
	Glow->SetCastShadows(false);
	Glow->MaxDrawDistance = 6000.f;
}

void AFNLootChest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNLootChest, bOpened);
}

void AFNLootChest::Open(AActor* Opener)
{
	if (!HasAuthority() || bOpened)
	{
		return;
	}
	bOpened = true;
	OnRep_Opened();
	MulticastOpened();

	FRandomStream Stream(Seed);
	// Chest odds: never grey, legendary about 1 in 14.
	static const float ChestRarity[5] = { 0.f, 40.f, 35.f, 18.f, 7.f };
	static const FName Ids[] = { TEXT("Pistol"), TEXT("SMG"), TEXT("Rifle"), TEXT("Shotgun"), TEXT("Sniper") };
	static const float WeaponWeights[] = { 14.f, 22.f, 30.f, 20.f, 14.f };
	float Total = 0.f;
	for (float W : WeaponWeights) { Total += W; }
	float X = Stream.FRandRange(0.f, Total);
	FName Id = Ids[0];
	for (int32 i = 0; i < 5; ++i)
	{
		if (X < WeaponWeights[i]) { Id = Ids[i]; break; }
		X -= WeaponWeights[i];
	}

	// Loot pops out in front of the chest (the side away from the hinge).
	const FVector Front = GetActorLocation() + GetActorRightVector() * 90.f;
	const FVector Side = GetActorForwardVector();
	if (const FFNWeaponDef* Def = FNWeapons::Find(Id))
	{
		FFNPickupData W;
		W.Type = EFNItemType::Weapon;
		W.WeaponId = Id;
		W.Amount = Def->MagSize;
		W.Rarity = FNRarity::Roll(Stream, ChestRarity);
		AFNPickup::SpawnPickup(GetWorld(), W, Front);

		FFNPickupData A;
		A.Type = EFNItemType::Ammo;
		A.AmmoType = Def->AmmoType;
		A.Amount = Def->AmmoType == EFNAmmoType::Shells ? 15 : Def->MagSize * 2;
		AFNPickup::SpawnPickup(GetWorld(), A, Front + Side * 55.f);
	}
	FFNPickupData C;
	const bool bShield = Stream.FRand() < 0.55f;
	C.Type = bShield ? EFNItemType::Shield : EFNItemType::Med;
	C.Amount = bShield ? 2 : 1;
	AFNPickup::SpawnPickup(GetWorld(), C, Front - Side * 55.f);
}

void AFNLootChest::OnRep_Opened()
{
	if (bOpened)
	{
		Glow->SetVisibility(false);
	}
}

void AFNLootChest::MulticastOpened_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		FNAudio::Reload(GetWorld(), TEXT("Rifle"), GetActorLocation(), true);
	}
}

void AFNLootChest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	if (bOpened)
	{
		LidAngle = FMath::FInterpTo(LidAngle, 80.f, DeltaSeconds, 8.f);   // stays in front of the wall behind the chest
		Hinge->SetRelativeRotation(FRotator(0.f, 0.f, -LidAngle));
		if (LidAngle > 79.5f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}
	// Soft pulse so closed chests are easy to spot inside dark rooms.
	GlowTime += DeltaSeconds;
	Glow->SetIntensity(2000.f + 900.f * FMath::Sin(GlowTime * 3.f));
}
