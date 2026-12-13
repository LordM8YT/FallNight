#include "FNPickup.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const TCHAR* LightAmmoMesh = TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Weapons/SM_Wep_Pistol_Ammo_Box_01.SM_Wep_Pistol_Ammo_Box_01");
	const TCHAR* HeavyAmmoMesh = TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Weapons/SM_Wep_Bullet_Ammo_Box_01.SM_Wep_Bullet_Ammo_Box_01");
	const TCHAR* ShellsMesh = TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Weapons/SM_Wep_Shotgun_Ammo_Box_01.SM_Wep_Shotgun_Ammo_Box_01");
	const TCHAR* MedMesh = TEXT("/Game/FallNight/Playtest/Props/SM_FN_MedicalBox.SM_FN_MedicalBox");   // copy of Synty SM_Prop_MedicalBox_01 (that folder is not cooked)
	const TCHAR* ShieldMesh = TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/Pickups/SM_PickUp_Armor_01.SM_PickUp_Armor_01");
}

FString AFNPickup::AmmoName(EFNAmmoType Type)
{
	switch (Type)
	{
	case EFNAmmoType::Light: return TEXT("Light ammo");
	case EFNAmmoType::Heavy: return TEXT("Heavy ammo");
	case EFNAmmoType::Shells: return TEXT("Shells");
	default: return TEXT("Ammo");
	}
}

FString FFNPickupData::GetLabel() const
{
	switch (Type)
	{
	case EFNItemType::Weapon:
		if (const FFNWeaponDef* Def = FNWeapons::Find(WeaponId))
		{
			return FString::Printf(TEXT("%s %s"), *FNRarity::Name(Rarity), *Def->DisplayName.ToString());
		}
		return WeaponId.ToString();
	case EFNItemType::Ammo: return FString::Printf(TEXT("%s x%d"), *AFNPickup::AmmoName(AmmoType), Amount);
	case EFNItemType::Med: return FString::Printf(TEXT("Medkit x%d"), Amount);
	case EFNItemType::Shield: return FString::Printf(TEXT("Shield cell x%d"), Amount);
	default: return TEXT("?");
	}
}

AFNPickup::AFNPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	// 150 m is plenty for loot, and keeps bandwidth down with 20 players.
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	SetNetUpdateFrequency(2.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(Root);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemMesh->SetRelativeLocation(FVector(0.f, 0.f, 20.f));

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(Root);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetRelativeLocation(FVector(0.f, 0.f, 35.f));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
	Glow->SetAttenuationRadius(160.f);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
	Glow->SetVisibility(false);
	Glow->MaxDrawDistance = 3500.f;   // hundreds of pickups: only light the ones nearby

	Spin = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Spin"));
	Spin->RotationRate = FRotator(0.f, 60.f, 0.f);
}

void AFNPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFNPickup, Data);
}

void AFNPickup::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisual();
}

AFNPickup* AFNPickup::SpawnPickup(UWorld* World, const FFNPickupData& InData, const FVector& Location)
{
	if (!World || (InData.Amount <= 0 && InData.Type != EFNItemType::Weapon))
	{
		return nullptr;
	}
	// Put it on the floor below the given point.
	FVector Spot = Location;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FNPickupGround), false);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0, 0, 60.f), Location - FVector(0, 0, 2000.f), Objects, Params))
	{
		Spot = Hit.ImpactPoint;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFNPickup* Pickup = World->SpawnActor<AFNPickup>(AFNPickup::StaticClass(), FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Spot), SpawnParams);
	if (Pickup)
	{
		Pickup->SetData(InData);
	}
	return Pickup;
}

void AFNPickup::SetData(const FFNPickupData& InData)
{
	Data = InData;
	ApplyVisual();
	ForceNetUpdate();
}

void AFNPickup::OnRep_Data()
{
	ApplyVisual();
}

void AFNPickup::ApplyVisual()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Data.Type == EFNItemType::Weapon)
	{
		USkeletalMesh* Mesh = nullptr;
		if (const FFNWeaponDef* Def = FNWeapons::Find(Data.WeaponId))
		{
			Mesh = Cast<USkeletalMesh>(Def->Mesh.TryLoad());
		}
		WeaponMesh->SetSkeletalMeshAsset(Mesh);
		WeaponMesh->SetVisibility(Mesh != nullptr);
		ItemMesh->SetVisibility(false);
		// Lie the weapon on its side so it reads as loot.
		WeaponMesh->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		// Rarity glow, brighter for better guns (grey is faint so it still reads on the floor).
		Glow->SetLightColor(FNRarity::Color(Data.Rarity));
		Glow->SetIntensity(Data.Rarity == EFNRarity::Common ? 600.f : 1500.f + 500.f * static_cast<int32>(Data.Rarity));
		Glow->SetVisibility(true);
		return;
	}

	const TCHAR* Path = MedMesh;
	switch (Data.Type)
	{
	case EFNItemType::Ammo:
		Path = Data.AmmoType == EFNAmmoType::Heavy ? HeavyAmmoMesh : (Data.AmmoType == EFNAmmoType::Shells ? ShellsMesh : LightAmmoMesh);
		break;
	case EFNItemType::Shield: Path = ShieldMesh; break;
	default: break;
	}
	Glow->SetVisibility(false);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
	ItemMesh->SetStaticMesh(Mesh);
	ItemMesh->SetVisibility(Mesh != nullptr);
	WeaponMesh->SetVisibility(false);
}
