// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FNPlaytestEditorLibrary.generated.h"

class UBlueprint;
class UAnimBlueprint;
class USkeleton;

UCLASS()
class FALLNIGHT_API UFNPlaytestEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool RemoveFunctionCallsAndCompile(UBlueprint* Blueprint, const TArray<FName>& FunctionNames);

	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool RefreshAndCompileAnimBlueprint(UAnimBlueprint* AnimationBlueprint);

	/** Registers a montage slot in its own slot group on the skeleton (so montages in different groups don't stop each other) and saves nothing. */
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool SetSkeletonSlotGroup(USkeleton* Skeleton, FName SlotName, FName GroupName);

	/** Sets bone translation retargeting (0 Animation, 1 Skeleton, 2 AnimationScaled, 3 AnimationRelative, 4 OrientAndScale) for a bone, optionally its children too. */
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool SetBoneTranslationRetargeting(USkeleton* Skeleton, FName BoneName, int32 Mode, bool bChildrenToo);

	/** Changes an Animation Blueprint's target skeleton (for moving an ABP to a compatible skeleton). */
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool SetAnimBlueprintSkeleton(UAnimBlueprint* AnimationBlueprint, USkeleton* Skeleton);

	/** Marks Other as a compatible skeleton of Skeleton (animations made for Other then play on Skeleton's meshes). */
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool AddCompatibleSkeleton(USkeleton* Skeleton, USkeleton* Other);

	/** Moves an animation asset (sequence or blend space) to another skeleton with the same bone names (Assign Skeleton). */
	UFUNCTION(BlueprintCallable, Category="Playtest|Editor")
	static bool ReplaceAnimSkeleton(UAnimationAsset* Asset, USkeleton* Skeleton);
#endif
};
