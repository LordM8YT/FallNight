// Copyright Epic Games, Inc. All Rights Reserved.

#include "FNPlaytestGameMode.h"

#include "FNPlaytestPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "UObject/ConstructorHelpers.h"

AFNPlaytestGameMode::AFNPlaytestGameMode()
{
	PlayerControllerClass = AFNPlaytestPlayerController::StaticClass();

	static ConstructorHelpers::FClassFinder<APawn> SoldierClass(TEXT("/Game/FallNight/Blueprints/BP_FN_Soldier"));
	if (SoldierClass.Class)
	{
		DefaultPawnClass = SoldierClass.Class;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Could not find /Game/FallNight/Blueprints/BP_FN_Soldier."));
	}

	static ConstructorHelpers::FClassFinder<AHUD> PlaytestHUDClass(
		TEXT("/Game/Pakker/EasyHudBuilder/Core/Utilities/BP_EHB_GameHUD"));
	if (PlaytestHUDClass.Class)
	{
		HUDClass = PlaytestHUDClass.Class;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Could not find /Game/Pakker/EasyHudBuilder/Core/Utilities/BP_EHB_GameHUD."));
	}

	bUseSeamlessTravel = true;
}
