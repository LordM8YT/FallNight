#include "FNBuildings.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	const TMap<FString, FFNBuildingVariant>& Variants()
	{
		static const TMap<FString, FFNBuildingVariant> V = {
			{TEXT("SM_FN_Oy3b_Bygg_kai_0"), {11.0f, 13.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_kai_1"), {9.0f, 11.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_kai_2"), {9.0f, 11.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_kai_3"), {12.0f, 12.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_kai_4"), {9.0f, 9.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_kai_5"), {9.0f, 13.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_0"), {12.0f, 10.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_1"), {11.0f, 13.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_2"), {9.0f, 12.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_3"), {10.0f, 10.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_4"), {12.0f, 9.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_bolig_5"), {10.0f, 9.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_0"), {11.0f, 9.0f, 4, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_1"), {13.0f, 13.0f, 4, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_2"), {13.0f, 11.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_3"), {12.0f, 9.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_4"), {11.0f, 12.0f, 2, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_sentrum_5"), {13.0f, 12.0f, 3, 3.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_industri_0"), {22.0f, 18.0f, 2, 5.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_industri_1"), {26.0f, 20.0f, 2, 5.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_industri_2"), {26.0f, 20.0f, 2, 5.5f}},
			{TEXT("SM_FN_Oy3b_Bygg_industri_3"), {26.0f, 18.0f, 1, 5.5f}},
		};
		return V;
	}
}

const FFNBuildingVariant* FNBuildings::Find(const AStaticMeshActor* Actor)
{
	const UStaticMeshComponent* C = Actor ? Actor->GetStaticMeshComponent() : nullptr;
	const UStaticMesh* Mesh = C ? C->GetStaticMesh() : nullptr;
	// Oy3c = Oy3b with the open cornice (same sizes).
	return Mesh ? Variants().Find(Mesh->GetName().Replace(TEXT("Oy3c"), TEXT("Oy3b"))) : nullptr;
}

FVector FNBuildings::ToWorld(const AStaticMeshActor* Actor, float X, float Y, float Z)
{
	return Actor->GetActorTransform().TransformPosition(FVector(X * 100.f, Y * 100.f, Z * 100.f));
}
