#include "FNZoneVisual.h"

#include "FNGameState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFNZoneVisual::AFNZoneVisual()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = false;

	Wall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wall"));
	RootComponent = Wall;
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->SetCastShadow(false);
	Wall->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Wall->SetStaticMesh(Cylinder.Object);
	}
}

void AFNZoneVisual::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Mat = Cast<UMaterialInterface>(WallMaterial.TryLoad()))
	{
		const int32 Num = FMath::Max(1, Wall->GetNumMaterials());
		for (int32 i = 0; i < Num; ++i)
		{
			Wall->SetMaterial(i, Mat);
		}
		bHasMaterial = true;
	}
	Wall->SetVisibility(false);
}

void AFNZoneVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	if (!GS || !GS->bZoneActive || !bHasMaterial)
	{
		Wall->SetVisibility(false);
		return;
	}
	const FVector Center = GS->GetZoneCenter();
	const float Radius = FMath::Max(GS->GetZoneRadius(), 10.f);
	// The engine cylinder is 100 units wide and tall, pivot in the middle.
	SetActorLocation(FVector(Center.X, Center.Y, Center.Z));
	SetActorScale3D(FVector(Radius / 50.f, Radius / 50.f, WallHeight / 100.f));
	Wall->SetVisibility(true);
}
