// Copyright Epic Games, Inc. All Rights Reserved.

#include "FNPlaytestEditorLibrary.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "AnimBlueprintExtension.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "EdGraph/EdGraph.h"
#include "Engine/Blueprint.h"
#include "K2Node_CallFunction.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Animation/Skeleton.h"

bool UFNPlaytestEditorLibrary::RemoveFunctionCallsAndCompile(
	UBlueprint* Blueprint,
	const TArray<FName>& FunctionNames)
{
	if (!Blueprint)
	{
		return false;
	}

	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);

	int32 RemovedNodeCount = 0;
	for (UEdGraph* Graph : Graphs)
	{
		for (int32 NodeIndex = Graph->Nodes.Num() - 1; NodeIndex >= 0; --NodeIndex)
		{
			UK2Node_CallFunction* CallNode = Cast<UK2Node_CallFunction>(Graph->Nodes[NodeIndex]);
			if (CallNode && FunctionNames.Contains(CallNode->FunctionReference.GetMemberName()))
			{
				CallNode->DestroyNode();
				++RemovedNodeCount;
			}
		}
	}

	FBlueprintEditorUtils::RefreshAllNodes(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipSave);
	UE_LOG(LogTemp, Log, TEXT("Removed %d incompatible debug function calls from %s."),
		RemovedNodeCount, *Blueprint->GetPathName());
	return Blueprint->Status != BS_Error;
}

bool UFNPlaytestEditorLibrary::RefreshAndCompileAnimBlueprint(UAnimBlueprint* AnimationBlueprint)
{
	if (!AnimationBlueprint)
	{
		return false;
	}

	FBlueprintEditorUtils::RefreshAllNodes(AnimationBlueprint);
	UAnimBlueprintExtension::RefreshExtensions(AnimationBlueprint);

	bool bHasSequencerMixerExtension = false;
	for (UAnimBlueprintExtension* Extension : UAnimBlueprintExtension::GetExtensions(AnimationBlueprint))
	{
		if (!Extension)
		{
			continue;
		}

		const FString ExtensionClassName = Extension->GetClass()->GetName();
		UE_LOG(LogTemp, Log, TEXT("AnimBlueprint %s has extension %s."),
			*AnimationBlueprint->GetPathName(), *ExtensionClassName);
		bHasSequencerMixerExtension |= ExtensionClassName == TEXT("AnimBlueprintExtension_SequencerMixerTarget");
	}

	FKismetEditorUtilities::CompileBlueprint(AnimationBlueprint, EBlueprintCompileOptions::SkipSave);
	UE_LOG(LogTemp, Log, TEXT("AnimBlueprint %s Sequencer Mixer extension present: %s."),
		*AnimationBlueprint->GetPathName(), bHasSequencerMixerExtension ? TEXT("yes") : TEXT("no"));
	return AnimationBlueprint->Status != BS_Error;
}
#endif

#if WITH_EDITOR
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"

// Editor helper: FN.ImportAudio imports every WAV in SourceAssets/FallNight/Audio into /Game/FallNight/Audio/Ambient
// (the MCP toolsets have no sound importer). Files named *_Loop.wav are set to loop.
static FAutoConsoleCommand GFNImportAudio(
	TEXT("FN.ImportAudio"),
	TEXT("Import SourceAssets/FallNight/Audio/*.wav into /Game/FallNight/Audio/Ambient"),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		const FString Dir = FPaths::ProjectDir() / TEXT("SourceAssets/FallNight/Audio");
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.wav")), true, false);
		TArray<UAssetImportTask*> Tasks;
		for (const FString& F : Files)
		{
			UAssetImportTask* Task = NewObject<UAssetImportTask>();
			Task->Filename = Dir / F;
			Task->DestinationPath = TEXT("/Game/FallNight/Audio/Ambient");
			Task->DestinationName = FPaths::GetBaseFilename(F);
			Task->bAutomated = true;
			Task->bReplaceExisting = true;
			Task->bSave = false;
			Tasks.Add(Task);
		}
		FAssetToolsModule::GetModule().Get().ImportAssetTasks(Tasks);
		for (UAssetImportTask* Task : Tasks)
		{
			for (UObject* Obj : Task->GetObjects())
			{
				if (USoundWave* Wave = Cast<USoundWave>(Obj))
				{
					Wave->bLooping = Wave->GetName().EndsWith(TEXT("_Loop"));
					Wave->MarkPackageDirty();
					UE_LOG(LogTemp, Display, TEXT("FN.ImportAudio: %s (loop %d)"), *Wave->GetPathName(), Wave->bLooping ? 1 : 0);
				}
			}
		}
	}));
bool UFNPlaytestEditorLibrary::SetSkeletonSlotGroup(USkeleton* Skeleton, FName SlotName, FName GroupName)
{
	if (!Skeleton || SlotName.IsNone() || GroupName.IsNone())
	{
		return false;
	}
	Skeleton->Modify();
	Skeleton->AddSlotGroupName(GroupName);
	Skeleton->SetSlotGroupName(SlotName, GroupName);
	Skeleton->MarkPackageDirty();
	return Skeleton->GetSlotGroupName(SlotName) == GroupName;
}

bool UFNPlaytestEditorLibrary::SetBoneTranslationRetargeting(USkeleton* Skeleton, FName BoneName, int32 Mode, bool bChildrenToo)
{
	if (!Skeleton)
	{
		return false;
	}
	const int32 Index = Skeleton->GetReferenceSkeleton().FindBoneIndex(BoneName);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Skeleton->Modify();
	Skeleton->SetBoneTranslationRetargetingMode(Index, static_cast<EBoneTranslationRetargetingMode::Type>(Mode), bChildrenToo);
	Skeleton->MarkPackageDirty();
	return true;
}

bool UFNPlaytestEditorLibrary::SetAnimBlueprintSkeleton(UAnimBlueprint* AnimationBlueprint, USkeleton* Skeleton)
{
	if (!AnimationBlueprint || !Skeleton)
	{
		return false;
	}
	AnimationBlueprint->Modify();
	AnimationBlueprint->TargetSkeleton = Skeleton;
	FBlueprintEditorUtils::RefreshAllNodes(AnimationBlueprint);
	FKismetEditorUtilities::CompileBlueprint(AnimationBlueprint);
	AnimationBlueprint->MarkPackageDirty();
	return AnimationBlueprint->TargetSkeleton == Skeleton;
}

bool UFNPlaytestEditorLibrary::AddCompatibleSkeleton(USkeleton* Skeleton, USkeleton* Other)
{
	if (!Skeleton || !Other || Skeleton == Other)
	{
		return false;
	}
	Skeleton->Modify();
	Skeleton->AddCompatibleSkeleton(Other);
	Skeleton->MarkPackageDirty();
	return Skeleton->IsCompatibleForEditor(Other);
}

bool UFNPlaytestEditorLibrary::ReplaceAnimSkeleton(UAnimationAsset* Asset, USkeleton* Skeleton)
{
	if (!Asset || !Skeleton)
	{
		return false;
	}
	Asset->Modify();
	const bool bOk = Asset->ReplaceSkeleton(Skeleton, false);
	Asset->MarkPackageDirty();
	return bOk && Asset->GetSkeleton() == Skeleton;
}

#endif
