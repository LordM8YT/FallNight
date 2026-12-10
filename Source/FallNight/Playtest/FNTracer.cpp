#include "FNTracer.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFNTracer::AFNTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	InitialLifeSpan = 0.08f;

	Streak = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Streak"));
	RootComponent = Streak;
	Streak->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Streak->SetCastShadow(false);
	Streak->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Streak->SetStaticMesh(Cylinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/FallNight/Playtest/M_FN_Tracer.M_FN_Tracer"));
	if (Mat.Succeeded())
	{
		Streak->SetMaterial(0, Mat.Object);
	}
}

void AFNTracer::Spawn(UWorld* World, const FVector& Start, const FVector& End)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FVector Dir = End - Start;
	const float Len = Dir.Size();
	if (Len < 50.f)
	{
		return;
	}
	// Skip the first metre so the streak does not cover the muzzle.
	const FVector From = Start + Dir / Len * FMath::Min(100.f, Len * .1f);
	const FVector Mid = (From + End) * .5f;
	const FRotator Rot = FRotationMatrix::MakeFromZ(Dir / Len).Rotator();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AFNTracer* T = World->SpawnActor<AFNTracer>(AFNTracer::StaticClass(), FTransform(Rot, Mid), P))
	{
		T->LengthScale = (End - From).Size() / 100.f;
		T->SetActorScale3D(FVector(T->Thickness, T->Thickness, T->LengthScale));
	}
}

void AFNTracer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Thin out over the short life.
	const float K = FMath::Clamp(1.f - Age / InitialLifeSpan, 0.05f, 1.f);
	SetActorScale3D(FVector(Thickness * K, Thickness * K, LengthScale));
}
