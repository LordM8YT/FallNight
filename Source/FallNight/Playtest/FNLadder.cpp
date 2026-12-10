#include "FNLadder.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFNLadder::AFNLadder()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // static level geometry; every machine has its own copy

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	Volume->SetupAttachment(Root);
	Volume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Volume->SetGenerateOverlapEvents(true);
	Volume->SetCanEverAffectNavigation(false);

	Parts = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Parts"));
	Parts->SetupAttachment(Root);
	Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Parts->SetStaticMesh(Cube.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Mat.Succeeded())
	{
		Parts->SetMaterial(0, Mat.Object);
	}
	Rebuild();
}

void AFNLadder::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AFNLadder::Rebuild()
{
	// The climb volume sits in front of the ladder (on the -X side) and reaches a bit above the top.
	const float Depth = 70.f;
	Volume->SetBoxExtent(FVector(Depth * 0.5f, FMath::Max(Width, 60.f) * 0.5f + 10.f, Height * 0.5f + 30.f));
	Volume->SetRelativeLocation(FVector(-Depth * 0.5f + 5.f, 0.f, Height * 0.5f + 30.f));

	Parts->ClearInstances();
	if (!bShowRungs)
	{
		return;
	}
	// The engine cube is 100 units; scale it into rails and rungs.
	for (const float Y : { -Width * 0.5f, Width * 0.5f })
	{
		Parts->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, Y, Height * 0.5f), FVector(0.06f, 0.06f, Height / 100.f)));
	}
	for (float Z = 30.f; Z < Height; Z += 35.f)
	{
		Parts->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, Z), FVector(0.04f, Width / 100.f, 0.04f)));
	}
}
