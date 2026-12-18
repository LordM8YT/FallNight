#include "FNCharacter.h"

#include "FNSettings.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "FNAudio.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "FNBRGameMode.h"
#include "FNBRPlayerController.h"
#include "FNHealthComponent.h"
#include "FNLadder.h"
#include "FNInventoryComponent.h"
#include "FNMovementComponent.h"
#include "FNPickup.h"
#include "FNLootChest.h"
#include "FNRadio.h"
#include "FNRadioTransmitter.h"
#include "FNBRPlayerController.h"
#include "FNTracer.h"
#include "FNPlayerState.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/IConsoleManager.h"

// Test only: 1 = keep the current body facing so the camera can orbit the character (animation screenshots).
// Test only: 0 turns the left-hand IK off, to see where the animation itself puts the hand.
static TAutoConsoleVariable<int32> CVarFNLeftHandIK(TEXT("fn.LeftHandIK"), 1, TEXT("Test: 0 disables the left-hand grip IK."));
static TAutoConsoleVariable<int32> CVarFNFreezeFacing(TEXT("fn.FreezeFacing"), 0, TEXT("Test: 1 keeps the character facing fixed while the camera turns."));

AFNCharacter::AFNCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFNMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	// Relevant across the whole island so shots (and their sound) reach players up to ~600 m away.
	SetNetCullDistanceSquared(FMath::Square(60000.f));

	Health = CreateDefaultSubobject<UFNHealthComponent>(TEXT("Health"));
	Inventory = CreateDefaultSubobject<UFNInventoryComponent>(TEXT("Inventory"));

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(GetMesh(), WeaponSocket);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCastShadow(true);

	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	{
		// Player skins: Synty Battle Royale figures, all on the same UE4-mannequin skeleton as ABP_FN_Synty.
		const TCHAR* SkinPaths[] = {
			TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/SK_Chr_MilitaryMale_01.SK_Chr_MilitaryMale_01"),
			TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/SK_Chr_MercenaryMale_01.SK_Chr_MercenaryMale_01"),
			TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/SK_Chr_GhillieSuit_01.SK_Chr_GhillieSuit_01"),
			TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/SK_Chr_RedneckMale_01.SK_Chr_RedneckMale_01") };
		for (const TCHAR* Path : SkinPaths)
		{
			Skins.Add(TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Path)));
		}
		static ConstructorHelpers::FObjectFinder<UPhysicsAsset> PA(TEXT("/Game/Pakker/Polygon_BattleRoyale/EpicContent/Mannequin/Character/Mesh/SK_Mannequin_PhysicsAsset.SK_Mannequin_PhysicsAsset"));
		RagdollPhysics = PA.Object;
	}

	// Over-the-shoulder camera.
	GetCameraBoom()->TargetArmLength = HipArmLength;
	GetCameraBoom()->SocketOffset = FVector(0.f, 55.f, 65.f);
	GetCameraBoom()->bEnableCameraLag = false;

	// Left wrist on the far (left) side of the handguard, so the animation's closed hand wraps under it (tuned 2026-12-09 with FNLeftGrip).
	LeftHandGrips.Add(TEXT("Rifle"), FVector(8.f, 28.f, 5.f));
	LeftHandGrips.Add(TEXT("SMG"), FVector(8.f, 18.f, 3.f));
	LeftHandGrips.Add(TEXT("Shotgun"), FVector(8.f, 38.f, 4.f));
	LeftHandGrips.Add(TEXT("Sniper"), FVector(8.f, 36.f, 4.f));
	// Gun in hand_r: the old offset left the gun ~9 cm above the fist; lowered so the pistol grip sits in the hand (tuned with FNGrip).
	{
		const FTransform LongGunGrip(FRotator(-1.761f, 87.844f, 1.804f), FVector(-0.532f, 4.121f, 3.749f));
		WeaponGrips.Add(TEXT("Rifle"), LongGunGrip);
		WeaponGrips.Add(TEXT("SMG"), LongGunGrip);
		WeaponGrips.Add(TEXT("Shotgun"), LongGunGrip);
		WeaponGrips.Add(TEXT("Sniper"), LongGunGrip);
	}
	LeftHandGrips.Add(TEXT("Pistol"), FVector(-3.f, 3.f, -9.f));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SoldierMesh(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin/SK_Chr_MilitaryMale_01.SK_Chr_MilitaryMale_01"));
	if (SoldierMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(SoldierMesh.Object);
	}
	static ConstructorHelpers::FClassFinder<UAnimInstance> SoldierAnim(TEXT("/Game/FallNight/Characters/Synty/ABP_FN_Synty"));
	if (SoldierAnim.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(SoldierAnim.Class);
	}
	// Sky drop canopy (Synty Battle Royale pack). Hidden until a drop starts.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ParachuteMeshAsset(TEXT("/Game/Pakker/Polygon_BattleRoyale/Meshes/Props/SM_Prop_Parachute_01.SM_Prop_Parachute_01"));
	// The canopy hangs from a pivot at the harness (chest height), so opening and swaying happen around the
	// player instead of squashing the mesh around its own origin.
	ParachuteRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ParachuteRoot"));
	ParachuteRoot->SetupAttachment(RootComponent);
	ParachuteRoot->SetRelativeLocation(FVector(0.f, 0.f, 35.f));
	Parachute = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Parachute"));
	Parachute->SetupAttachment(ParachuteRoot);
	Parachute->SetStaticMesh(ParachuteMeshAsset.Object);
	Parachute->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parachute->SetGenerateOverlapEvents(false);
	Parachute->SetVisibility(false);
	Parachute->SetCastShadow(true);
	if (ParachuteMeshAsset.Object)
	{
		// About 4.8 m across; the lowest point of the rigging (where the cords meet) sits on the harness pivot.
		const FBox B = ParachuteMeshAsset.Object->GetBoundingBox();
		const float Width = FMath::Max(1.f, FMath::Max(B.GetSize().X, B.GetSize().Y));
		ParachuteBaseScale = 480.f / Width;
		Parachute->SetRelativeScale3D(FVector(ParachuteBaseScale));
		// The Synty canopy's span runs along its X; turn it 90 degrees so the span goes across the player's shoulders.
		const FRotator Turn(0.f, -90.f, 0.f);   // open cells (leading edge) face forward
		Parachute->SetRelativeRotation(Turn);
		Parachute->SetRelativeLocation(Turn.RotateVector(FVector(-B.GetCenter().X, -B.GetCenter().Y, -B.Min.Z) * ParachuteBaseScale));
	}
	static ConstructorHelpers::FObjectFinder<UInputAction> JumpIA(TEXT("/Game/UE_Maler/Input/Actions/IA_Jump.IA_Jump"));
	static ConstructorHelpers::FObjectFinder<UInputAction> MoveIA(TEXT("/Game/UE_Maler/Input/Actions/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> LookIA(TEXT("/Game/UE_Maler/Input/Actions/IA_Look.IA_Look"));
	static ConstructorHelpers::FObjectFinder<UInputAction> MouseLookIA(TEXT("/Game/UE_Maler/Input/Actions/IA_MouseLook.IA_MouseLook"));
	JumpAction = JumpIA.Object;
	MoveAction = MoveIA.Object;
	LookAction = LookIA.Object;
	MouseLookAction = MouseLookIA.Object;

	static ConstructorHelpers::FObjectFinder<UParticleSystem> Gunshot(TEXT("/Game/Pakker/Polygon_BattleRoyale/FX/PS_FX_Gunshot.PS_FX_Gunshot"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> Sparks(TEXT("/Game/Pakker/Polygon_BattleRoyale/FX/PS_FX_Sparks.PS_FX_Sparks"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> Blood(TEXT("/Game/Pakker/Polygon_BattleRoyale/FX/PS_FX_Blood.PS_FX_Blood"));
	MuzzleFX = Gunshot.Object;
	ImpactFX = Sparks.Object;
	BloodFX = Blood.Object;

	// Rifle family and shotgun: Animation Starter Pack (made for the UE4 mannequin skeleton the Synty figures use).
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> FireMM(TEXT("/Game/FallNight/Characters/Synty/ASPS/Fire_Rifle_Hip_S.Fire_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> FireADS(TEXT("/Game/FallNight/Characters/Synty/ASPS/Fire_Rifle_Ironsights_S.Fire_Rifle_Ironsights_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReloadMM(TEXT("/Game/FallNight/Characters/Synty/ASPS/Reload_Rifle_Hip_S.Reload_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ReloadADS(TEXT("/Game/FallNight/Characters/Synty/ASPS/Reload_Rifle_Ironsights_S.Reload_Rifle_Ironsights_S"));
	FireMontage = FireMM.Object;
	FireADSMontage = FireADS.Object;
	ReloadMontage = ReloadMM.Object;
	ReloadADSMontage = ReloadADS.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> PFire(TEXT("/Game/FallNight/Characters/Synty/Loco3/MM_Pistol_Fire_SynN.MM_Pistol_Fire_SynN"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> PReload(TEXT("/Game/FallNight/Characters/Synty/Loco3/MM_Pistol_Reload_SynN.MM_Pistol_Reload_SynN"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> SFire(TEXT("/Game/FallNight/Characters/Synty/ASPS/Fire_Shotgun_Hip_S.Fire_Shotgun_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> SReload(TEXT("/Game/FallNight/Characters/Synty/ASPS/Reload_Shotgun_Hip_S.Reload_Shotgun_Hip_S"));
	PistolFireMontage = PFire.Object;
	PistolReloadMontage = PReload.Object;
	ShotgunFireMontage = SFire.Object;
	ShotgunReloadMontage = SReload.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CrouchIdle(TEXT("/Game/FallNight/Characters/Synty/Loco3/M_Neutral_Crouch_Idle_Loop_SynN.M_Neutral_Crouch_Idle_Loop_SynN"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CrouchMove(TEXT("/Game/FallNight/Characters/Synty/Loco3/M_Neutral_Crouch_Loop_F_SynN.M_Neutral_Crouch_Loop_F_SynN"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> HitReact(TEXT("/Game/FallNight/Characters/Synty/Loco3/MM_HitReact_Front_Lgt_01_SynN.MM_HitReact_Front_Lgt_01_SynN"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Climb(TEXT("/Game/FallNight/Characters/Synty/Loco3/AS_FN_Ladder2_Climb_Anim_Manny1_SynN.AS_FN_Ladder2_Climb_Anim_Manny1_SynN"));
	CrouchIdleAnim = CrouchIdle.Object;
	CrouchMoveAnim = CrouchMove.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CIA(TEXT("/Game/FallNight/Characters/Synty/ASPS/Crouch_Idle_Rifle_Hip_S.Crouch_Idle_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CWF(TEXT("/Game/FallNight/Characters/Synty/ASPS/Crouch_Walk_Fwd_Rifle_Hip_S.Crouch_Walk_Fwd_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CWB(TEXT("/Game/FallNight/Characters/Synty/ASPS/Crouch_Walk_Bwd_Rifle_Hip_S.Crouch_Walk_Bwd_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CWL(TEXT("/Game/FallNight/Characters/Synty/ASPS/Crouch_Walk_Lt_Rifle_Hip_S.Crouch_Walk_Lt_Rifle_Hip_S"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> CWR(TEXT("/Game/FallNight/Characters/Synty/ASPS/Crouch_Walk_Rt_Rifle_Hip_S.Crouch_Walk_Rt_Rifle_Hip_S"));
	CrouchIdleArmedAnim = CIA.Object;
	CrouchMoveArmedAnims = { CWF.Object, CWB.Object, CWL.Object, CWR.Object };
	HitReactAnim = HitReact.Object;
	LadderClimbAnim = Climb.Object;
}

void AFNCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFNCharacter, bIsAiming, COND_SkipOwner);
	DOREPLIFETIME(AFNCharacter, SkinIndex);
	DOREPLIFETIME(AFNCharacter, bDeploying);
}

void AFNCharacter::OnRep_SkinIndex()
{
	ApplySkin();
}

void AFNCharacter::StartDeploy()
{
	if (!HasAuthority())
	{
		return;
	}
	bDeploying = true;
	ApplyDeployState();
	ForceNetUpdate();
}

void AFNCharacter::OnRep_Deploying()
{
	ApplyDeployState();
}

void AFNCharacter::ApplyDeployState()
{
	UFNMovementComponent* Move = GetFNMovement();
	if (!Move)
	{
		return;
	}
	if (DefaultAirControl < 0.f)
	{
		DefaultAirControl = Move->AirControl;
	}
	Move->bDeploying = bDeploying;
	Move->AirControl = bDeploying ? DeployAirControl : DefaultAirControl;
	if (bDeploying)
	{
		Move->bWantsToSprint = false;
		if (Move->MovementMode != MOVE_Falling && Move->UpdatedComponent && Move->HasValidData())
		{
			Move->SetMovementMode(MOVE_Falling);
		}
	}
}

void AFNCharacter::ApplySkin()
{
	if (!Skins.IsValidIndex(SkinIndex))
	{
		return;
	}
	if (USkeletalMesh* SkinAsset = Skins[SkinIndex].LoadSynchronous())
	{
		if (GetMesh()->GetSkeletalMeshAsset() != SkinAsset)
		{
			GetMesh()->SetSkeletalMeshAsset(SkinAsset);
		}
	}
	if (RagdollPhysics && !GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetPhysicsAsset(RagdollPhysics);
	}
}

void AFNCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && Skins.Num() > 0)
	{
		// Random Synty figure per player (replicated, so everyone sees the same one).
		SkinIndex = static_cast<uint8>(FMath::RandRange(0, Skins.Num() - 1));
	}
	ApplySkin();
	if (GetMesh()->DoesSocketExist(WeaponSocket))
	{
		WeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocket);
	}
	else
	{
		// Manny skeleton: no weapon socket on the mesh, so hold the gun on hand_r with the grip offset measured from the old rig.
		WeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
		WeaponMesh->SetRelativeTransform(GetRightGrip(ShownWeaponId));
	}
	Inventory->OnInventoryChanged.AddUObject(this, &AFNCharacter::HandleInventoryChanged);
	Health->OnHealthChanged.AddDynamic(this, &AFNCharacter::HandleHealthChanged);
	// Muzzle flash light: one component per character, moved to the muzzle per shot and faded in Tick.
	if (!MuzzleLight)
	{
		MuzzleLight = NewObject<UPointLightComponent>(this, TEXT("FNMuzzleLight"));
		MuzzleLight->SetupAttachment(GetRootComponent());
		MuzzleLight->SetMobility(EComponentMobility::Movable);
		MuzzleLight->SetIntensity(0.f);
		MuzzleLight->SetAttenuationRadius(1400.f);
		MuzzleLight->SetLightColor(FLinearColor(1.f, 0.66f, 0.32f));
		MuzzleLight->SetCastShadows(false);
		MuzzleLight->RegisterComponent();
	}
	LastSeenHealth = Health->Health + Health->Shield;
	LastSeenShield = Health->Shield;
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		// Slot animations must never move the capsule; movement is server-authoritative.
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
	if (HasAuthority())
	{
		Health->OnDied.AddDynamic(this, &AFNCharacter::HandleDied);
	}
	UpdateWeaponVisual();
}

void AFNCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	// The game mode decides if damage is on (warm-up vs match).
	if (const AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		Health->bCanTakeDamage = GM->IsDamageEnabled();
	}
	// Same look every round: the lobby choice, or the first random roll, sticks to the player.
	if (AFNPlayerState* PS = NewController ? NewController->GetPlayerState<AFNPlayerState>() : nullptr)
	{
		if (Skins.IsValidIndex(PS->PreferredSkin))
		{
			SetSkinServer(PS->PreferredSkin);
		}
		else
		{
			PS->PreferredSkin = SkinIndex;
			PS->ForceNetUpdate();
		}
	}
}

void AFNCharacter::SetSkinServer(int32 Index)
{
	if (!HasAuthority() || !Skins.IsValidIndex(Index))
	{
		return;
	}
	SkinIndex = static_cast<uint8>(Index);
	ApplySkin();
	ForceNetUpdate();
}

FString AFNCharacter::SkinDisplayName(int32 Index)
{
	switch (Index)
	{
	case 1: return TEXT("MERCENARY");
	case 2: return TEXT("GHILLIE");
	case 3: return TEXT("REDNECK");
	default: return TEXT("SOLDIER");
	}
}

UFNMovementComponent* AFNCharacter::GetFNMovement() const
{
	return Cast<UFNMovementComponent>(GetCharacterMovement());
}

bool AFNCharacter::IsDead() const
{
	return Health && Health->bDead;
}

bool AFNCharacter::HasWeaponEquipped() const
{
	return Inventory && Inventory->GetActiveWeaponDef() != nullptr;
}

bool AFNCharacter::IsHeadUnderWater() const
{
	return GetActorLocation().Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 20.f < SeaLevel;
}

void AFNCharacter::ClientPickupFeedback_Implementation()
{
	FNAudio::Play2D(GetWorld(), FNAudio::Pick(TEXT("UI"), TEXT("Lyra_UI_Lobby_Select"), 1, 0), .45f);
}

bool AFNCharacter::IsSprinting() const
{
	const UFNMovementComponent* Move = GetFNMovement();
	return Move && Move->IsSprinting();
}

// ---------------------------------------------------------------- Input

void AFNCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	RebindGameplayKeys();
}

void AFNCharacter::RebindGameplayKeys()
{
	UInputComponent* IC = InputComponent;
	if (!IC)
	{
		return;
	}
	// Only BindKey bindings live in KeyBindings (movement, look and jump are Enhanced Input actions).
	IC->KeyBindings.Reset();
	const UFNGameUserSettings* S = UFNGameUserSettings::Get();
	auto K = [S](const TCHAR* Id, const FKey& Def) { return S ? S->GetKey(FName(Id)) : Def; };
	IC->BindKey(K(TEXT("Fire"), EKeys::LeftMouseButton), IE_Pressed, this, &AFNCharacter::OnFirePressed);
	IC->BindKey(K(TEXT("Fire"), EKeys::LeftMouseButton), IE_Released, this, &AFNCharacter::OnFireReleased);
	IC->BindKey(K(TEXT("Aim"), EKeys::RightMouseButton), IE_Pressed, this, &AFNCharacter::OnAimPressed);
	IC->BindKey(K(TEXT("Aim"), EKeys::RightMouseButton), IE_Released, this, &AFNCharacter::OnAimReleased);
	IC->BindKey(K(TEXT("Reload"), EKeys::R), IE_Pressed, this, &AFNCharacter::OnReloadPressed);
	IC->BindKey(K(TEXT("Interact"), EKeys::E), IE_Pressed, this, &AFNCharacter::OnInteractPressed);
	IC->BindKey(K(TEXT("Weapon1"), EKeys::One), IE_Pressed, this, &AFNCharacter::OnSlot1);
	IC->BindKey(K(TEXT("Weapon2"), EKeys::Two), IE_Pressed, this, &AFNCharacter::OnSlot2);
	IC->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AFNCharacter::OnSwapWeapon);
	IC->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AFNCharacter::OnSwapWeapon);
	IC->BindKey(K(TEXT("Medkit"), EKeys::Three), IE_Pressed, this, &AFNCharacter::OnUseMed);
	IC->BindKey(K(TEXT("Shield"), EKeys::Four), IE_Pressed, this, &AFNCharacter::OnUseShield);
	IC->BindKey(K(TEXT("Sprint"), EKeys::LeftShift), IE_Pressed, this, &AFNCharacter::OnSprintPressed);
	IC->BindKey(K(TEXT("Sprint"), EKeys::LeftShift), IE_Released, this, &AFNCharacter::OnSprintReleased);
	IC->BindKey(K(TEXT("Crouch"), EKeys::C), IE_Pressed, this, &AFNCharacter::OnCrouchPressed);
	if (K(TEXT("Crouch"), EKeys::C) == EKeys::C)
	{
		IC->BindKey(EKeys::LeftControl, IE_Pressed, this, &AFNCharacter::OnCrouchPressed);
	}
}

void AFNCharacter::OnFirePressed()
{
	bTriggerHeld = true;
	bSemiAutoLatched = false;
	CurrentRecoilShots = 0;
	TryFireLocal();
}

void AFNCharacter::OnFireReleased()
{
	bTriggerHeld = false;
	bSemiAutoLatched = false;
}

void AFNCharacter::DebugSetPose(bool bAim, bool bCrouch)
{
	SetAimingLocal(bAim);
	if (bCrouch && !bIsCrouched)
	{
		Crouch();
	}
	else if (!bCrouch && bIsCrouched)
	{
		UnCrouch();
	}
}

void AFNCharacter::SetAimingLocal(bool bAim)
{
	bIsAiming = bAim;
	if (UFNMovementComponent* Move = GetFNMovement())
	{
		Move->bWantsToAim = bAim;
		if (bAim)
		{
			Move->bWantsToSprint = false;
		}
	}
	ServerSetAiming(bAim);
}

void AFNCharacter::OnAimPressed()
{
	if (!IsDead())
	{
		SetAimingLocal(true);
		FNAudio::Play2D(GetWorld(), FNAudio::Pick(TEXT("Foley_Misc"), TEXT("Lyra_ZoomIn"), 3), .35f);
	}
}

void AFNCharacter::OnAimReleased()
{
	if (bIsAiming)
	{
		FNAudio::Play2D(GetWorld(), FNAudio::Pick(TEXT("Foley_Misc"), TEXT("Lyra_ZoomOut"), 3), .3f);
	}
	SetAimingLocal(false);
}

void AFNCharacter::OnReloadPressed()
{
	if (!IsDead())
	{
		ServerReload();
	}
}

void AFNCharacter::OnInteractPressed()
{
	UpdateFocusedPickup();
	if (AFNRadioTransmitter* Radio = FocusedRadio.Get())
	{
		// The panel is local; the server checks everything again when the player presses SEND.
		if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetController()))
		{
			PC->OpenRadioPanel(Radio);
		}
	}
	else if (AFNLootChest* Chest = FocusedChest.Get())
	{
		ServerOpenChest(Chest);
	}
	else if (AFNPickup* Pickup = FocusedPickup.Get())
	{
		ServerPickup(Pickup);
	}
}

void AFNCharacter::OnSlot1() { ServerEquipSlot(0); }
void AFNCharacter::OnSlot2() { ServerEquipSlot(1); }
void AFNCharacter::OnSwapWeapon() { ServerEquipSlot(Inventory->ActiveSlot == 0 ? 1 : 0); }
void AFNCharacter::OnUseMed() { ServerUseItem(EFNInventoryAction::UsingMed); }
void AFNCharacter::OnUseShield() { ServerUseItem(EFNInventoryAction::UsingShield); }

void AFNCharacter::OnSprintPressed()
{
	if (UFNMovementComponent* Move = GetFNMovement())
	{
		Move->bWantsToSprint = true;
	}
	if (bIsAiming)
	{
		SetAimingLocal(false);
	}
}

void AFNCharacter::OnSprintReleased()
{
	if (UFNMovementComponent* Move = GetFNMovement())
	{
		Move->bWantsToSprint = false;
	}
}

void AFNCharacter::OnCrouchPressed()
{
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

// ---------------------------------------------------------------- Tick

void AFNCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateParachute(DeltaSeconds);

	if (HasAuthority())
	{
		RecordPosition();
	}

	// Face the aim direction while holding a weapon; free running when unarmed; face the ladder while climbing.
	const UFNMovementComponent* Move = GetFNMovement();
	const AFNLadder* Ladder = Move && Move->IsOnLadder() ? Move->GetLadder() : nullptr;
	const bool bFaceAim = !IsDead() && !Ladder && (HasWeaponEquipped() || bIsAiming);
	const bool bFreeze = CVarFNFreezeFacing.GetValueOnGameThread() != 0;
	bUseControllerRotationYaw = bFaceAim && !bFreeze;
	GetCharacterMovement()->bOrientRotationToMovement = !bFaceAim && !Ladder && !bFreeze;
	if (Ladder && (HasAuthority() || IsLocallyControlled()))
	{
		SetActorRotation(FRotator(0.f, Ladder->GetActorRotation().Yaw, 0.f));
	}
	UpdateWeaponTilt(DeltaSeconds);
	PushAnimVars();
	UpdateLoopAnims();
	UpdateFootsteps(DeltaSeconds);
	if (MuzzleLight)
	{
		// Two frames of warm light at the muzzle; fades instead of popping off.
		const float Now = GetWorld()->GetTimeSeconds();
		const float Left = MuzzleLightUntil - Now;
		const float Intensity = Left > 0.f ? 12000.f * FMath::Clamp(Left / 0.06f, 0.f, 1.f) : 0.f;
		if (Intensity > 0.f || MuzzleLight->Intensity > 0.f)
		{
			MuzzleLight->SetIntensity(Intensity);
		}
	}

	if (IsLocallyControlled() && !IsDead())
	{
		if (AController* C = GetController())
		{
			const FRotator R = C->GetControlRotation();
			if (!FMath::IsNearlyZero(R.Roll))
			{
				C->SetControlRotation(FRotator(R.Pitch, R.Yaw, 0.f));
			}
		}
		if (bTriggerHeld)
		{
			TryFireLocal();
		}
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= NextFocusCheck)
		{
			NextFocusCheck = Now + 0.1f;
			UpdateFocusedPickup();
		}
		UpdateCamera(DeltaSeconds);
	}
}

void AFNCharacter::DoMove(float Right, float Forward)
{
	const UFNMovementComponent* Move = GetFNMovement();
	if (Move && Move->IsOnLadder())
	{
		// On a ladder forward/back means up/down.
		AddMovementInput(FVector::UpVector, Forward);
		return;
	}
	Super::DoMove(Right, Forward);
}

UAnimSequenceBase* AFNCharacter::GetFireAnim() const
{
	if (ShownWeaponId == TEXT("Pistol") && PistolFireMontage) return PistolFireMontage;
	if (ShownWeaponId == TEXT("Shotgun") && ShotgunFireMontage) return ShotgunFireMontage;
	return (bIsAiming && FireADSMontage) ? FireADSMontage : FireMontage;
}

UAnimSequenceBase* AFNCharacter::GetReloadAnim() const
{
	if (ShownWeaponId == TEXT("Pistol") && PistolReloadMontage) return PistolReloadMontage;
	if (ShownWeaponId == TEXT("Shotgun") && ShotgunReloadMontage) return ShotgunReloadMontage;
	return (bIsAiming && ReloadADSMontage) ? ReloadADSMontage : ReloadMontage;
}

void AFNCharacter::PushAnimVars()
{
	UAnimInstance* Anim = GetNetMode() == NM_DedicatedServer ? nullptr : GetMesh()->GetAnimInstance();
	if (!Anim)
	{
		return;
	}
	const bool bArmed = !ShownWeaponId.IsNone() && !IsDead();
	const bool bPistol = bArmed && ShownWeaponId == TEXT("Pistol");
	const bool bShotgun = bArmed && ShownWeaponId == TEXT("Shotgun");
	const int32 Type = !bArmed ? 0 : bPistol ? 2 : bShotgun ? 3 : 1;
	UClass* K = Anim->GetClass();
	auto SetBool = [&](const TCHAR* Name, bool V)
	{
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(K, Name)) P->SetPropertyValue_InContainer(Anim, V);
	};
	SetBool(TEXT("IsArmed"), bArmed);
	SetBool(TEXT("IsPistol"), bPistol);
	SetBool(TEXT("IsShotgun"), bShotgun);
	SetBool(TEXT("IsAiming"), bArmed && bIsAiming);
	if (FIntProperty* P = FindFProperty<FIntProperty>(K, TEXT("WeaponType"))) P->SetPropertyValue_InContainer(Anim, Type);

	// Left hand on the weapon (all weapons): wrist target in weapon space -> hand_r bone space for the ABP's Two Bone IK.
	float IKAlpha = 0.f;
	FVector IKTarget = FVector::ZeroVector;
	const bool bReloading = Inventory && Inventory->Action == EFNInventoryAction::Reloading;
	const bool bClimbing = GetCharacterMovement() && GetCharacterMovement()->MovementMode == MOVE_Flying;
	if (bArmed && !bClimbing && WeaponMesh && WeaponMesh->IsVisible() && CVarFNLeftHandIK.GetValueOnGameThread() != 0)
	{
		const FVector* Grip = LeftHandGrips.Find(ShownWeaponId);
		FVector Local = Grip ? *Grip : LeftHandGripDefault;
		if (bReloading && Inventory->ActionDuration > 0.f)
		{
			// The reload animations were made for the gun higher in the hand, so the free hand missed the magazine by ~9 cm.
			// Keep the hand on the gun instead: grip -> magazine -> down and out (old mag) -> magazine -> grip.
			const AGameStateBase* GSB = GetWorld()->GetGameState();
			const float Now = GSB ? GSB->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
			const float T = FMath::Clamp(1.f - (Inventory->ActionEndServerTime - Now) / Inventory->ActionDuration, 0.f, 1.f);
			const FVector Mag(Local.X * 0.6f, Local.Y * 0.45f, Local.Z - 10.f);
			const FVector Out = Mag + FVector(10.f, -6.f, -32.f);
			auto S = [](float A, float B, float X) { return FMath::SmoothStep(A, B, X); };
			if (T < 0.15f)      Local = FMath::Lerp(Local, Mag, S(0.f, 0.15f, T));
			else if (T < 0.45f) Local = FMath::Lerp(Mag, Out, S(0.15f, 0.45f, T));
			else if (T < 0.75f) Local = FMath::Lerp(Out, Mag, S(0.45f, 0.75f, T));
			else                Local = FMath::Lerp(Mag, Local, S(0.75f, 1.f, T));
		}
		const FVector World = WeaponMesh->GetComponentTransform().TransformPosition(Local);
		const FTransform HandR = GetMesh()->GetSocketTransform(TEXT("hand_r"), RTS_World);
		IKTarget = HandR.InverseTransformPosition(World);
		IKAlpha = 1.f;
	}
	LeftHandIKAlphaSmoothed = FMath::FInterpTo(LeftHandIKAlphaSmoothed, IKAlpha, GetWorld()->GetDeltaSeconds(), 12.f);
	if (FFloatProperty* P = FindFProperty<FFloatProperty>(K, TEXT("LeftHandIKAlpha"))) P->SetPropertyValue_InContainer(Anim, LeftHandIKAlphaSmoothed);
	if (FDoubleProperty* P = FindFProperty<FDoubleProperty>(K, TEXT("LeftHandIKAlpha"))) P->SetPropertyValue_InContainer(Anim, LeftHandIKAlphaSmoothed);
	if (FStructProperty* P = FindFProperty<FStructProperty>(K, TEXT("LeftHandIK")))
	{
		// Only write when it really is a vector; a same-named struct of another type would be corrupted.
		if (IKAlpha > 0.f && P->Struct == TBaseStructure<FVector>::Get()) { *P->ContainerPtrToValuePtr<FVector>(Anim) = IKTarget; }
	}
}

void AFNCharacter::UpdateLoopAnims()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (!Anim)
	{
		return;
	}
	// Crouch and ladder poses run as looping slot animations on top of the locomotion graph.
	UAnimSequenceBase* Wanted = nullptr;
	float Rate = 1.f;
	if (!IsDead())
	{
		if (GetCharacterMovement()->MovementMode == MOVE_Flying)
		{
			Wanted = LadderClimbAnim;
			const float Vz = GetVelocity().Z;
			Rate = FMath::Abs(Vz) > 20.f ? FMath::Sign(Vz) * 1.f : 0.f;
		}
		else if (bIsCrouched)
		{
			const float Speed2D = GetVelocity().Size2D();
			const bool bArmedCrouch = !ShownWeaponId.IsNone() && CrouchIdleArmedAnim && CrouchMoveArmedAnims.Num() == 4;
			if (!bArmedCrouch)
			{
				Wanted = Speed2D > 30.f ? CrouchMoveAnim : CrouchIdleAnim;
			}
			else if (Speed2D <= 30.f)
			{
				Wanted = CrouchIdleArmedAnim;
			}
			else
			{
				// Pick the walk that matches the move direction relative to the body, and match its stride to the speed.
				const FVector Local = GetActorTransform().InverseTransformVectorNoScale(GetVelocity().GetSafeNormal2D());
				const int32 Dir = FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X >= 0.f ? 0 : 1) : (Local.Y < 0.f ? 2 : 3);
				Wanted = CrouchMoveArmedAnims[Dir];
				Rate = FMath::Clamp(Speed2D / 185.f, 0.5f, 1.6f);
			}
		}
	}
	const bool bLoopPlaying = LoopMontage && Anim->Montage_IsPlaying(LoopMontage);
	if (!Wanted)
	{
		if (bLoopPlaying)
		{
			Anim->Montage_Stop(0.2f, LoopMontage);
		}
		LoopMontage = nullptr;
		LoopAnim = nullptr;
		return;
	}
	// Armed crouch goes in the lower-body slot so the upper-body weapon layer keeps the gun in the hands;
	// unarmed crouch and the ladder use the full-body slot.
	const bool bArmedNow = !ShownWeaponId.IsNone();
	const FName WantedSlot = (Wanted != LadderClimbAnim && bArmedNow) ? CrouchSlot : FullBodySlot;
	if (Wanted != LoopAnim || WantedSlot != LoopSlot || !bLoopPlaying)
	{
		if (bLoopPlaying)
		{
			// Stop the old loop even when the slot stays the same, or every direction change in crouch
			// leaves another 10 s montage playing on the same slot for the rest of the match.
			Anim->Montage_Stop(0.2f, LoopMontage);
		}
		// Fire / reload run in the upper-body slot (own slot group), so a loop can start underneath them.
		LoopMontage = Anim->PlaySlotAnimationAsDynamicMontage(Wanted, WantedSlot, 0.2f, 0.2f, 1.f, 10000);
		LoopAnim = Wanted;
		LoopSlot = WantedSlot;
	}
	if (LoopMontage && (Wanted == LadderClimbAnim || CrouchMoveArmedAnims.Contains(Wanted)))
	{
		Anim->Montage_SetPlayRate(LoopMontage, Rate);
	}
}

void AFNCharacter::UpdateFootsteps(float DeltaSeconds)
{
	// Steps follow replicated movement, so every machine hears every player without extra network traffic.
	if (GetNetMode() == NM_DedicatedServer || IsDead() || !GetCharacterMovement()->IsMovingOnGround())
	{
		StepDistance = 0.f;
		return;
	}
	const float Speed = GetVelocity().Size2D();
	if (Speed < 120.f)
	{
		return;
	}
	StepDistance += Speed * DeltaSeconds;
	const float Stride = bIsCrouched ? 95.f : (Speed > 520.f ? 175.f : 135.f);
	if (StepDistance >= Stride)
	{
		StepDistance = 0.f;
		bLeftFoot = !bLeftFoot;
		float Volume = bIsCrouched ? .25f : (Speed > 520.f ? 1.f : .6f);
		if (IsLocallyControlled())
		{
			Volume *= .55f;
		}
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const UPrimitiveComponent* Floor = GetCharacterMovement()->CurrentFloor.HitResult.GetComponent();
		const UStaticMeshComponent* FloorMesh = Cast<UStaticMeshComponent>(Floor);
		const bool bSoft = FloorMesh && FloorMesh->GetStaticMesh() && FloorMesh->GetStaticMesh()->GetName().Contains(TEXT("Terreng"));
		FNAudio::Footstep(GetWorld(), Feet, bLeftFoot, Volume, bSoft);
	}
}

void AFNCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (bDeploying && (HasAuthority() || IsLocallyControlled()))
	{
		// Drop over: back to normal movement. The owning client ends it too so its prediction matches the server.
		bDeploying = false;
		ApplyDeployState();
		if (HasAuthority())
		{
			ForceNetUpdate();
		}
	}
	const float FallSpeed = FMath::Abs(GetVelocity().Z);
	FNAudio::Land(GetWorld(), Hit.ImpactPoint, FMath::Clamp(FallSpeed / 900.f, .3f, 1.f));
}

void AFNCharacter::HandleHealthChanged()
{
	const float Now = Health->Health + Health->Shield;
	LastSeenHealth = Now;
	if (LastSeenShield > 0.f && Health->Shield <= 0.f && !IsDead())
	{
		// Shield broke.
		FNAudio::PlayAt(GetWorld(), FNAudio::Pick(TEXT("Impacts"), TEXT("Lyra_ImpactGlass"), 7), GetActorLocation() + FVector(0, 0, 40.f), FNAudio::ERange::Impact, 1.f, .9f);
	}
	LastSeenShield = Health->Shield;
}

void AFNCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	if (!HasAuthority() || !Health || Health->bDead)
	{
		return;
	}
	if (Health->bCanTakeDamage)
	{
		Health->ApplyDamage(100000.f, nullptr, TEXT("World"), false, true);
		return;
	}
	if (AGameModeBase* GM = GetWorld()->GetAuthGameMode())
	{
		if (AActor* Start = GM->FindPlayerStart(GetController()))
		{
			GetCharacterMovement()->StopMovementImmediately();
			TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
		}
	}
}

void AFNCharacter::DoLook(float Yaw, float Pitch)
{
	const UFNGameUserSettings* S = UFNGameUserSettings::Get();
	const float Sens = S ? (bIsAiming ? S->MouseSensitivity * S->AimSensitivity : S->MouseSensitivity) : 1.f;
	Super::DoLook(Yaw * Sens, Pitch * Sens * (S && S->bInvertMouseY ? -1.f : 1.f));
}

void AFNCharacter::UpdateCamera(float DeltaSeconds)
{
	const float TargetLength = bDeploying ? DeployArmLength : (bIsAiming ? AimArmLength : HipArmLength);
	const UFNGameUserSettings* S = UFNGameUserSettings::Get();
	const float Hip = S ? FMath::Clamp(S->FieldOfView, 70.f, 110.f) : HipFOV;
	const float TargetFOV = bIsAiming ? Hip * (AimFOV / HipFOV) : Hip;
	GetCameraBoom()->TargetArmLength = FMath::FInterpTo(GetCameraBoom()->TargetArmLength, TargetLength, DeltaSeconds, 12.f);
	GetFollowCamera()->SetFieldOfView(FMath::FInterpTo(GetFollowCamera()->FieldOfView, TargetFOV, DeltaSeconds, 12.f));
}

void AFNCharacter::UpdateFocusedPickup()
{
	FocusedPickup = nullptr;
	const AController* PC = GetController();
	if (!PC)
	{
		return;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();
	const FVector Me = GetActorLocation();
	float BestScore = -1.f;
	for (TActorIterator<AFNPickup> It(GetWorld()); It; ++It)
	{
		AFNPickup* Pickup = *It;
		const FVector Loc = Pickup->GetActorLocation() + FVector(0, 0, 25.f);
		const float Dist = FVector::Dist(Me, Loc);
		if (Dist > InteractRange)
		{
			continue;
		}
		const float Facing = FVector::DotProduct(ViewDir, (Loc - ViewLoc).GetSafeNormal());
		const float Score = Facing * 2.f + (1.f - Dist / InteractRange);
		if (Facing > 0.5f && Score > BestScore)
		{
			BestScore = Score;
			FocusedPickup = Pickup;
		}
	}
	FocusedChest = nullptr;
	for (TActorIterator<AFNLootChest> It(GetWorld()); It; ++It)
	{
		if (It->bOpened)
		{
			continue;
		}
		const FVector Loc = It->GetActorLocation() + FVector(0, 0, 30.f);
		const float Dist = FVector::Dist(Me, Loc);
		if (Dist > InteractRange + 60.f)
		{
			continue;
		}
		const float Facing = FVector::DotProduct(ViewDir, (Loc - ViewLoc).GetSafeNormal());
		const float Score = Facing * 2.f + (1.f - Dist / (InteractRange + 60.f)) + 0.1f;
		if (Facing > 0.4f && Score > BestScore)
		{
			BestScore = Score;
			FocusedChest = *It;
			FocusedPickup = nullptr;
		}
	}
	// Radio transmitters (The Last Transmission): same scoring, only while not sky diving.
	FocusedRadio = nullptr;
	if (!bDeploying && !IsDead())
	{
		for (TActorIterator<AFNRadioTransmitter> It(GetWorld()); It; ++It)
		{
			const FVector Loc = It->GetInteractLocation();
			const float Dist = FVector::Dist(Me, Loc);
			if (Dist > InteractRange + 60.f)
			{
				continue;
			}
			const float Facing = FVector::DotProduct(ViewDir, (Loc - ViewLoc).GetSafeNormal());
			const float Score = Facing * 2.f + (1.f - Dist / (InteractRange + 60.f)) + 0.15f;
			if (Facing > 0.4f && Score > BestScore)
			{
				BestScore = Score;
				FocusedRadio = *It;
				FocusedChest = nullptr;
				FocusedPickup = nullptr;
			}
		}
	}
}

void AFNCharacter::ServerOpenChest_Implementation(AFNLootChest* Chest)
{
	if (!Chest || IsDead() || FVector::Dist(Chest->GetActorLocation(), GetActorLocation()) > InteractRange + 200.f)
	{
		return;
	}
	Chest->Open(this);
	ClientPickupFeedback();
}

// ---------------------------------------------------------------- Shooting (client side)

float AFNCharacter::GetCurrentSpread() const
{
	const FFNWeaponDef* Def = Inventory ? Inventory->GetActiveWeaponDef() : nullptr;
	if (!Def)
	{
		return 0.f;
	}
	float Spread = Def->SpreadDegrees * FNRarity::SpreadMult(Inventory->GetActiveRarity());
	if (bIsAiming)
	{
		Spread *= 0.45f;
	}
	if (GetCharacterMovement()->IsFalling())
	{
		Spread *= 2.5f;
	}
	else if (GetVelocity().Size2D() > 300.f)
	{
		Spread *= 1.6f;
	}
	if (bIsCrouched)
	{
		Spread *= 0.8f;
	}
	return Spread;
}

void AFNCharacter::ComputePelletDirs(const FFNWeaponDef& Def, const FVector& Dir, int32 Seed, TArray<FVector>& OutDirs) const
{
	FRandomStream Stream(Seed);
	const float HalfAngle = FMath::DegreesToRadians(GetCurrentSpread() * 0.5f);
	OutDirs.Reset();
	for (int32 i = 0; i < FMath::Max(1, Def.Pellets); ++i)
	{
		OutDirs.Add(HalfAngle > 0.f ? Stream.VRandCone(Dir, HalfAngle) : Dir);
	}
}

void AFNCharacter::TryFireLocal()
{
	const FFNWeaponDef* Def = Inventory->GetActiveWeaponDef();
	AController* C = GetController();
	if (!Def || !C || IsDead() || bSemiAutoLatched)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < LocalNextFireTime || Inventory->Action == EFNInventoryAction::Reloading)
	{
		return;
	}
	if (Inventory->GetActiveMag() <= 0)
	{
		bSemiAutoLatched = true;
		FNAudio::DryFire(GetWorld(), Def->Id);
		ServerReload();
		return;
	}
	LocalNextFireTime = Now + 1.f / FMath::Max(0.1f, Def->ShotsPerSecond);
	if (!Def->bAutomatic)
	{
		bSemiAutoLatched = true;
	}
	if (UFNMovementComponent* Move = GetFNMovement())
	{
		Move->bWantsToSprint = false;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	C->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector Dir = ViewRot.Vector();
	const int32 Seed = FMath::Rand();
	ServerFire(ViewLoc, Dir, Seed);

	// Local prediction: tracers to where we think the bullets go. The server result is authoritative.
	if (!HasAuthority())
	{
		TArray<FVector> Dirs;
		ComputePelletDirs(*Def, Dir, Seed, Dirs);
		TArray<FVector> Ends;
		TArray<bool> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FNLocalShot), false, this);
		for (const FVector& D : Dirs)
		{
			FHitResult Hit;
			const FVector End = ViewLoc + D * Def->RangeCm;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc + Dir * 50.f, End, ECC_Visibility, Params);
			Ends.Add(bHit ? Hit.ImpactPoint : End);
			Hits.Add(bHit && Cast<AFNCharacter>(Hit.GetActor()) != nullptr);
		}
		PlayShotFX(GetMuzzleLocation(), Ends, Hits, Def->Id);
	}

	// Recoil: kick the camera up a bit, more for each shot in a burst.
	CurrentRecoilShots++;
	FRotator Control = C->GetControlRotation();
	const float Kick = Def->RecoilPitch * (bIsAiming ? 0.6f : 1.f) * FMath::Min(1.f + CurrentRecoilShots * 0.05f, 1.6f);
	Control.Pitch += Kick;
	Control.Yaw += FMath::FRandRange(-0.25f, 0.25f) * Def->RecoilPitch;
	C->SetControlRotation(Control);
}

FVector AFNCharacter::GetMuzzleLocation() const
{
	if (WeaponMesh && WeaponMesh->GetSkeletalMeshAsset())
	{
		if (WeaponMesh->DoesSocketExist(MuzzleSocket))
		{
			return WeaponMesh->GetSocketLocation(MuzzleSocket);
		}
		const FBoxSphereBounds Bounds = WeaponMesh->Bounds;
		return Bounds.Origin + GetBaseAimRotation().Vector() * Bounds.SphereRadius;
	}
	return GetPawnViewLocation();
}

void AFNCharacter::PlayShotFX(const FVector& Start, const TArray<FVector>& Ends, const TArray<bool>& HitPlayer, FName WeaponId)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	LastShotTime = GetWorld()->GetTimeSeconds();
	if (MuzzleLight)
	{
		MuzzleLight->SetWorldLocation(Start);
		MuzzleLightUntil = GetWorld()->GetTimeSeconds() + 0.06f;
	}
	if (MuzzleFX)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), MuzzleFX, Start, GetBaseAimRotation(), FVector(0.5f));
	}
	if (FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, Start);
	}
	else
	{
		// The weapon that fired, not whatever is in the hand when the message arrives (swap/death in between).
		FNAudio::Shot(GetWorld(), WeaponId, Start, IsLocallyControlled());
	}
	if (Ends.Num() > 0)
	{
		FNAudio::Impact(GetWorld(), Ends[0], HitPlayer.IsValidIndex(0) && HitPlayer[0]);
	}
	// Bullets passing close to the local player (not the shooter) whiz by.
	if (!IsLocallyControlled())
	{
		if (APlayerController* LocalPC = GetWorld()->GetFirstPlayerController())
		{
			if (LocalPC->IsLocalController() && LocalPC->PlayerCameraManager)
			{
				const FVector Ear = LocalPC->PlayerCameraManager->GetCameraLocation();
				for (const FVector& E : Ends)
				{
					const FVector Closest = FMath::ClosestPointOnSegment(Ear, Start, E);
					if (FVector::DistSquared(Closest, Ear) < FMath::Square(350.f) && FVector::DistSquared(Closest, E) > FMath::Square(100.f))
					{
						FNAudio::WhizBy(GetWorld(), Closest);
						break;
					}
				}
			}
		}
	}
	if (GetFireAnim() && GetMesh()->GetAnimInstance())
	{
		GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(GetFireAnim(), ActionSlot, 0.05f, 0.15f);
	}
	for (int32 i = 0; i < Ends.Num(); ++i)
	{
		const bool bPlayer = HitPlayer.IsValidIndex(i) && HitPlayer[i];
		if (UParticleSystem* FX = bPlayer ? BloodFX.Get() : ImpactFX.Get())
		{
			UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), FX, Ends[i], FRotator::ZeroRotator, FVector(0.4f));
		}
		AFNTracer::Spawn(GetWorld(), Start, Ends[i]);
	}
}

void AFNCharacter::MulticastShotFX_Implementation(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<bool>& HitPlayer, FName WeaponId)
{
	// The shooting client already played its own predicted effect.
	if (IsLocallyControlled() && !HasAuthority())
	{
		return;
	}
	TArray<FVector> Points;
	for (const FVector_NetQuantize& E : Ends)
	{
		Points.Add(E);
	}
	PlayShotFX(Start, Points, HitPlayer, WeaponId);
}

// ---------------------------------------------------------------- Shooting (server side)

void AFNCharacter::RecordPosition()
{
	const AGameStateBase* GS = GetWorld()->GetGameState();
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	FFNPositionSample Sample;
	Sample.Time = Now;
	Sample.Location = GetActorLocation();
	Sample.HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	History.Add(Sample);
	// Keep one second.
	int32 Remove = 0;
	while (Remove < History.Num() - 2 && History[Remove].Time < Now - 1.f)
	{
		++Remove;
	}
	if (Remove > 0)
	{
		History.RemoveAt(0, Remove, EAllowShrinking::No);
	}
}

bool AFNCharacter::GetRewoundCapsule(float Time, FVector& OutLocation, float& OutHalfHeight) const
{
	OutLocation = GetActorLocation();
	OutHalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (History.Num() == 0 || Time >= History.Last().Time)
	{
		return true;
	}
	for (int32 i = History.Num() - 1; i > 0; --i)
	{
		const FFNPositionSample& Newer = History[i];
		const FFNPositionSample& Older = History[i - 1];
		if (Older.Time <= Time)
		{
			const float Span = FMath::Max(Newer.Time - Older.Time, KINDA_SMALL_NUMBER);
			const float Alpha = FMath::Clamp((Time - Older.Time) / Span, 0.f, 1.f);
			OutLocation = FMath::Lerp(Older.Location, Newer.Location, Alpha);
			OutHalfHeight = FMath::Lerp(Older.HalfHeight, Newer.HalfHeight, Alpha);
			return true;
		}
	}
	OutLocation = History[0].Location;
	OutHalfHeight = History[0].HalfHeight;
	return true;
}

void AFNCharacter::ServerFire_Implementation(FVector_NetQuantize CameraStart, FVector_NetQuantizeNormal Direction, int32 Seed)
{
	const FFNWeaponDef* Def = Inventory->GetActiveWeaponDef();
	if (!Def || IsDead())
	{
		return;
	}
	UWorld* World = GetWorld();
	const float WorldNow = World->GetTimeSeconds();
	// Fire-rate check with some slack for network bunching.
	const float Interval = 1.f / FMath::Max(0.1f, Def->ShotsPerSecond);
	if (WorldNow - ServerLastFireTime < Interval * 0.7f)
	{
		return;
	}
	FVector Dir = FVector(Direction).GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	// Direction is checked before the round is taken, so a degenerate shot never eats ammo silently.
	if (!Inventory->ConsumeRound())
	{
		return;
	}
	ServerLastFireTime = WorldNow;
	FNRadio::NoteGunfire(World, GetActorLocation());

	// The camera must be near the player; otherwise fall back to the eyes.
	FVector CamStart = CameraStart;
	if (FVector::DistSquared(CamStart, GetActorLocation()) > FMath::Square(900.f))
	{
		CamStart = GetPawnViewLocation();
	}
	// Start the ray level with the player, so nothing behind them can be hit.
	const FVector RayStart = CamStart + Dir * FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - CamStart, Dir));

	// How far back in time did the shooter see the others?
	float Rewind = 0.f;
	if (!IsLocallyControlled())
	{
		if (const APlayerState* PS = GetPlayerState())
		{
			// Half the round trip: the shooter saw the others as they were when his shot left, plus
			// the client's interpolation delay (the fixed 50 ms). Using the full RTT made hits land
			// ~100 ms too late at 200 ms ping (shot behind cover).
			Rewind = FMath::Clamp(PS->GetPingInMilliseconds() * 0.0005f + 0.05f, 0.f, MaxRewindSeconds);
		}
	}
	const AGameStateBase* GS = World->GetGameState();
	const float RewindTime = (GS ? GS->GetServerWorldTimeSeconds() : WorldNow) - Rewind;

	TArray<FVector> PelletDirs;
	ComputePelletDirs(*Def, Dir, Seed, PelletDirs);

	FCollisionObjectQueryParams WorldObjects;
	WorldObjects.AddObjectTypesToQuery(ECC_WorldStatic);
	WorldObjects.AddObjectTypesToQuery(ECC_WorldDynamic);
	WorldObjects.AddObjectTypesToQuery(ECC_Destructible);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FNServerShot), true, this);

	const FVector Eye = GetPawnViewLocation();
	const AFNPlayerState* MyPS = GetPlayerState<AFNPlayerState>();

	TMap<AFNCharacter*, TPair<float, bool>> DamageByVictim;
	TArray<FVector_NetQuantize> Ends;
	TArray<bool> HitPlayers;

	for (const FVector& PelletDir : PelletDirs)
	{
		const FVector RayEnd = RayStart + PelletDir * Def->RangeCm;
		FHitResult WorldHit;
		const bool bWorldHit = World->LineTraceSingleByObjectType(WorldHit, RayStart, RayEnd, WorldObjects, Params);
		FVector End = bWorldHit ? WorldHit.ImpactPoint : RayEnd;

		// Test rewound capsules of everyone else.
		AFNCharacter* BestVictim = nullptr;
		float BestDist = FVector::Dist(RayStart, End);
		FVector BestPoint = End;
		bool bBestHead = false;
		for (TActorIterator<AFNCharacter> It(World); It; ++It)
		{
			AFNCharacter* Other = *It;
			if (Other == this || Other->IsDead())
			{
				continue;
			}
			FVector Loc;
			float HalfHeight;
			Other->GetRewoundCapsule(RewindTime, Loc, HalfHeight);
			const float Radius = Other->GetCapsuleComponent()->GetScaledCapsuleRadius() * 1.1f + 4.f;
			const FVector AxisTop = Loc + FVector(0, 0, FMath::Max(0.f, HalfHeight - Radius));
			const FVector AxisBottom = Loc - FVector(0, 0, FMath::Max(0.f, HalfHeight - Radius));
			FVector OnRay, OnAxis;
			FMath::SegmentDistToSegmentSafe(RayStart, End, AxisBottom, AxisTop, OnRay, OnAxis);
			if (FVector::DistSquared(OnRay, OnAxis) > FMath::Square(Radius))
			{
				continue;
			}
			const float Dist = FVector::Dist(RayStart, OnRay);
			if (Dist < BestDist)
			{
				BestDist = Dist;
				BestVictim = Other;
				BestPoint = OnRay;
				bBestHead = OnRay.Z >= Loc.Z + HalfHeight * 0.62f;
			}
		}

		// The bullet really leaves the gun, not the camera: a wall between us and the target stops it.
		if (BestVictim)
		{
			FHitResult Blocker;
			if (World->LineTraceSingleByObjectType(Blocker, Eye, BestPoint, WorldObjects, Params) &&
				FVector::Dist(Blocker.ImpactPoint, BestPoint) > 40.f)
			{
				BestVictim = nullptr;
				BestPoint = Blocker.ImpactPoint;
			}
		}

		if (BestVictim)
		{
			const AFNPlayerState* VictimPS = BestVictim->GetPlayerState<AFNPlayerState>();
			const bool bSameTeam = MyPS && VictimPS && MyPS != VictimPS && MyPS->TeamId != INDEX_NONE && MyPS->TeamId == VictimPS->TeamId;
			if (!bSameTeam)
			{
				// Damage falls off over the last 40% of the range.
				const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(Def->RangeCm * 0.6f, Def->RangeCm), FVector2D(1.f, 0.5f), BestDist);
				const float Damage = Def->Damage * FNRarity::DamageMult(Inventory->GetActiveRarity()) * Falloff * (bBestHead ? Def->HeadshotMultiplier : 1.f);
				TPair<float, bool>& Entry = DamageByVictim.FindOrAdd(BestVictim);
				Entry.Key += Damage;
				Entry.Value |= bBestHead;
			}
		}
		Ends.Add(BestPoint);
		HitPlayers.Add(BestVictim != nullptr);
	}

	AFNBRPlayerController* MyPC = Cast<AFNBRPlayerController>(GetController());
	for (const TPair<AFNCharacter*, TPair<float, bool>>& Pair : DamageByVictim)
	{
		AFNCharacter* Victim = Pair.Key;
		const float Dealt = Victim->Health->ApplyDamage(Pair.Value.Key, GetController(), Def->Id, Pair.Value.Value);
		if (Dealt > 0.f)
		{
			Victim->MulticastHitReact();
			if (AFNPlayerState* PS = GetPlayerState<AFNPlayerState>())
			{
				PS->DamageDealt += FMath::RoundToInt(Dealt);
			}
			if (MyPC)
			{
				MyPC->ClientHitConfirm(Pair.Value.Value, Victim->IsDead(), Dealt);
			}
			if (AFNBRPlayerController* VictimPC = Cast<AFNBRPlayerController>(Victim->GetController()))
			{
				VictimPC->ClientTookDamage(GetActorLocation(), Dealt);
			}
		}
	}

	MulticastShotFX(GetMuzzleLocation(), Ends, HitPlayers, Def->Id);
}

void AFNCharacter::MulticastHitReact_Implementation()
{
	if (IsDead() || !HitReactAnim || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && !(LoopMontage && Anim->Montage_IsPlaying(LoopMontage)))
	{
		Anim->PlaySlotAnimationAsDynamicMontage(HitReactAnim, FullBodySlot, 0.05f, 0.2f, 1.3f);
	}
}

void AFNCharacter::ServerReload_Implementation()
{
	if (!IsDead())
	{
		Inventory->StartReload();
	}
}

void AFNCharacter::ServerEquipSlot_Implementation(int32 Slot)
{
	if (!IsDead())
	{
		Inventory->SetActiveSlot(Slot);
	}
}

void AFNCharacter::ServerUseItem_Implementation(EFNInventoryAction Request)
{
	if (!IsDead() && (Request == EFNInventoryAction::UsingMed || Request == EFNInventoryAction::UsingShield))
	{
		Inventory->StartUse(Request);
	}
}

void AFNCharacter::ServerSetAiming_Implementation(bool bAim)
{
	bIsAiming = bAim && !IsDead();
}

void AFNCharacter::ServerPickup_Implementation(AFNPickup* Pickup)
{
	if (!Pickup || IsDead() || FVector::Dist(Pickup->GetActorLocation(), GetActorLocation()) > InteractRange + 100.f)
	{
		return;
	}
	FFNPickupData Data = Pickup->Data;
	switch (Data.Type)
	{
	case EFNItemType::Weapon:
	{
		FFNWeaponSlot Replaced;
		Inventory->AddWeapon(Data.WeaponId, Data.Amount, Replaced, Data.Rarity);
		if (!Replaced.IsEmpty())
		{
			// Swap: the old weapon stays on the ground where the new one was.
			FFNPickupData Old;
			Old.Type = EFNItemType::Weapon;
			Old.WeaponId = Replaced.WeaponId;
			Old.Amount = Replaced.AmmoInMag;
			Old.Rarity = Replaced.Rarity;
			Pickup->SetData(Old);
			ClientPickupFeedback();
			return;
		}
		Data.Amount = 0;
		break;
	}
	case EFNItemType::Ammo: Data.Amount -= Inventory->AddAmmo(Data.AmmoType, Data.Amount); break;
	case EFNItemType::Med: Data.Amount -= Inventory->AddMeds(Data.Amount); break;
	case EFNItemType::Shield: Data.Amount -= Inventory->AddShieldCells(Data.Amount); break;
	}
	ClientPickupFeedback();
	if (Data.Amount > 0)
	{
		Pickup->SetData(Data);
	}
	else
	{
		Pickup->Destroy();
	}
}

void AFNCharacter::DebugFireAt(const FVector& Target)
{
	AController* C = GetController();
	if (!C)
	{
		return;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	C->GetPlayerViewPoint(ViewLoc, ViewRot);
	C->SetControlRotation((Target - ViewLoc).Rotation());
	bSemiAutoLatched = false;
	LocalNextFireTime = 0.f;
	TryFireLocal();
	// Undo the recoil kick so repeated test shots stay on target.
	C->SetControlRotation((Target - ViewLoc).Rotation());
}

void AFNCharacter::DebugPickup(AFNPickup* Pickup)
{
	ServerPickup_Implementation(Pickup);
}

// ---------------------------------------------------------------- Match support

void AFNCharacter::ResetForMatch(bool bDamageEnabled)
{
	Inventory->ServerClear();
	Health->ResetForMatch(bDamageEnabled);
}

void AFNCharacter::GiveWeapon(FName WeaponId, int32 ReserveAmmo)
{
	const FFNWeaponDef* Def = FNWeapons::Find(WeaponId);
	if (!Def)
	{
		return;
	}
	FFNWeaponSlot Replaced;
	Inventory->AddWeapon(WeaponId, Def->MagSize, Replaced);
	Inventory->AddAmmo(Def->AmmoType, ReserveAmmo);
}

void AFNCharacter::DropInventory()
{
	const FVector Base = GetActorLocation();
	int32 Index = 0;
	auto Spot = [&Base, &Index]()
	{
		const float Angle = Index++ * 50.f;
		return Base + FRotator(0.f, Angle, 0.f).Vector() * (60.f + 15.f * Index);
	};
	for (const FFNWeaponSlot& Slot : Inventory->Slots)
	{
		if (!Slot.IsEmpty())
		{
			FFNPickupData D;
			D.Type = EFNItemType::Weapon;
			D.WeaponId = Slot.WeaponId;
			D.Amount = Slot.AmmoInMag;
			D.Rarity = Slot.Rarity;
			AFNPickup::SpawnPickup(GetWorld(), D, Spot());
		}
	}
	for (int32 i = 0; i < static_cast<int32>(EFNAmmoType::Count); ++i)
	{
		if (Inventory->Ammo.IsValidIndex(i) && Inventory->Ammo[i] > 0)
		{
			FFNPickupData D;
			D.Type = EFNItemType::Ammo;
			D.AmmoType = static_cast<EFNAmmoType>(i);
			D.Amount = Inventory->Ammo[i];
			AFNPickup::SpawnPickup(GetWorld(), D, Spot());
		}
	}
	if (Inventory->Meds > 0)
	{
		FFNPickupData D;
		D.Type = EFNItemType::Med;
		D.Amount = Inventory->Meds;
		AFNPickup::SpawnPickup(GetWorld(), D, Spot());
	}
	if (Inventory->ShieldCells > 0)
	{
		FFNPickupData D;
		D.Type = EFNItemType::Shield;
		D.Amount = Inventory->ShieldCells;
		AFNPickup::SpawnPickup(GetWorld(), D, Spot());
	}
	Inventory->ServerClear();
}

void AFNCharacter::HandleDied(AController* Killer, AActor* Victim, FName WeaponId, bool bHeadshot)
{
	DropInventory();
	bIsAiming = false;
	MulticastDeath();
	if (AFNBRGameMode* GM = GetWorld()->GetAuthGameMode<AFNBRGameMode>())
	{
		GM->NotifyCharacterKilled(this, Killer, WeaponId, bHeadshot);
	}
	SetLifeSpan(25.f);
}

void AFNCharacter::MulticastDeath_Implementation()
{
	bTriggerHeld = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	WeaponMesh->SetVisibility(false);
	if (GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetAllBodiesSimulatePhysics(true);
		GetMesh()->SetSimulatePhysics(true);
		GetMesh()->WakeAllRigidBodies();
	}
}

void AFNCharacter::HandleInventoryChanged()
{
	const FName Before = ShownWeaponId;
	UpdateWeaponVisual();
	if (Before != ShownWeaponId && !ShownWeaponId.IsNone() && HasActorBegunPlay())
	{
		FNAudio::PlayAt(GetWorld(), FNAudio::Pick(TEXT("Foley_Misc"), TEXT("Lyra_WeaponSwap"), 3), GetActorLocation(), FNAudio::ERange::Footstep, .7f);
	}
	// Reload animation on every machine when a reload starts.
	const uint8 Action = static_cast<uint8>(Inventory->Action);
	if (Action != LastAction && Inventory->Action == EFNInventoryAction::Reloading)	{
		if (GetReloadAnim() && GetMesh()->GetAnimInstance())
		{
			GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(GetReloadAnim(), ActionSlot, 0.15f, 0.25f);
		}
		const FName Wid = Inventory->GetActiveWeaponId();
		FNAudio::Reload(GetWorld(), Wid, GetActorLocation(), false);
		const float Dur = FNWeapons::Find(Wid) ? FNWeapons::Find(Wid)->ReloadSeconds : 2.f;
		FTimerHandle& H = ReloadSoundTimer;
		GetWorldTimerManager().ClearTimer(ReloadSoundTimer);
		TWeakObjectPtr<AFNCharacter> Weak(this);
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak, Wid]()
		{
			if (Weak.IsValid() && Weak->Inventory->Action == EFNInventoryAction::Reloading)
			{
				FNAudio::Reload(Weak->GetWorld(), Wid, Weak->GetActorLocation(), true);
			}
		}), Dur * 0.65f, false);
	}
	else if (Action != LastAction && (Inventory->Action == EFNInventoryAction::UsingMed || Inventory->Action == EFNInventoryAction::UsingShield))
	{
		// Medkit / shield cell, heard by everyone nearby (the action itself is server-driven, this is local audio).
		FNAudio::UseItem(GetWorld(), Inventory->Action == EFNInventoryAction::UsingMed, GetActorLocation());
	}
	LastAction = Action;
}

void AFNCharacter::UpdateWeaponVisual()
{
	const FName Id = Inventory ? Inventory->GetActiveWeaponId() : NAME_None;
	if (Id == ShownWeaponId && (Id.IsNone() || WeaponMesh->GetSkeletalMeshAsset()))
	{
		return;
	}
	ShownWeaponId = Id;
	USkeletalMesh* NewMesh = nullptr;
	if (const FFNWeaponDef* Def = FNWeapons::Find(Id))
	{
		NewMesh = Cast<USkeletalMesh>(Def->Mesh.TryLoad());
	}
	WeaponMesh->SetSkeletalMeshAsset(NewMesh);
	WeaponMesh->SetVisibility(NewMesh != nullptr && !IsDead());
	if (!GetMesh()->DoesSocketExist(WeaponSocket))
	{
		// The pistol keeps the Lyra poses, the other guns use the Animation Starter Pack poses; each holds the gun differently.
		WeaponMesh->SetRelativeTransform(GetRightGrip(Id));
	}
}

FTransform AFNCharacter::GetRightGrip(FName Id) const
{
	if (const FTransform* T = WeaponGrips.Find(Id))
	{
		return *T;
	}
	return Id == TEXT("Pistol") ? PistolGripOffset : WeaponGripOffset;
}

void AFNCharacter::DebugSetGrip(FName Id, const FTransform& T)
{
	WeaponGrips.Add(Id, T);
	if (Id == ShownWeaponId && !GetMesh()->DoesSocketExist(WeaponSocket))
	{
		WeaponMesh->SetRelativeTransform(T);
	}
}

void AFNCharacter::DebugSetLeftGrip(FName Id, const FVector& V)
{
	LeftHandGrips.Add(Id, V);
}

void AFNCharacter::DebugDumpHands() const
{
	const FTransform W = WeaponMesh->GetComponentTransform();
	const FBoxSphereBounds B = WeaponMesh->GetSkeletalMeshAsset() ? WeaponMesh->GetSkeletalMeshAsset()->GetBounds() : FBoxSphereBounds();
	const FTransform G = GetRightGrip(ShownWeaponId);
	UE_LOG(LogTemp, Display, TEXT("FNHands: weapon=%s bounds origin=%s extent=%s grip loc=%s rot=%s"), *ShownWeaponId.ToString(),
		*B.Origin.ToString(), *B.BoxExtent.ToString(), *G.GetLocation().ToString(), *G.Rotator().ToString());
	static const TCHAR* Bones[] = { TEXT("hand_r"), TEXT("hand_l"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("upperarm_r"), TEXT("lowerarm_twist_01_r"),
		TEXT("index_01_r"), TEXT("index_03_r"), TEXT("middle_01_r"), TEXT("thumb_03_r"),
		TEXT("index_01_l"), TEXT("index_03_l"), TEXT("middle_01_l"), TEXT("middle_03_l"), TEXT("pinky_03_l"), TEXT("thumb_01_l"), TEXT("thumb_03_l") };
	for (const TCHAR* Bone : Bones)
	{
		if (GetMesh()->GetBoneIndex(Bone) == INDEX_NONE) continue;
		const FTransform BT = GetMesh()->GetSocketTransform(Bone, RTS_World);
		UE_LOG(LogTemp, Display, TEXT("FNHands:   %s weapon-space=%s rot=%s"), Bone,
			*W.InverseTransformPosition(BT.GetLocation()).ToString(), *(BT.GetRotation() * W.GetRotation().Inverse()).Rotator().ToString());
	}
	for (const TPair<FName, FVector>& L : LeftHandGrips)
	{
		UE_LOG(LogTemp, Display, TEXT("FNHands: left grip %s = %s"), *L.Key.ToString(), *L.Value.ToString());
	}
}

void AFNCharacter::UpdateWeaponTilt(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer || !WeaponMesh || GetMesh()->DoesSocketExist(WeaponSocket) || ShownWeaponId.IsNone())
	{
		return;
	}
	const bool bLongGun = ShownWeaponId != TEXT("Pistol");
	const float Target = (bLongGun && !bIsAiming) ? 1.f : 0.f;
	HipTiltAlpha = FMath::FInterpTo(HipTiltAlpha, Target, DeltaSeconds, 10.f);
	const FQuat Q = FQuat::Slerp(FQuat::Identity, HipTilt.Quaternion(), HipTiltAlpha);
	// Rotate about the grip (weapon space): v -> P + Q (v - P).
	const FTransform Local(Q, HipTiltPivot - Q.RotateVector(HipTiltPivot));
	WeaponMesh->SetRelativeTransform(Local * GetRightGrip(ShownWeaponId));
}

void AFNCharacter::UpdateParachute(float DeltaSeconds)
{
	if (!Parachute || !ParachuteRoot || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Opens over ~0.6 s when the drop starts, collapses quickly on landing, sways a little in between.
	const float Target = bDeploying && !IsDead() ? 1.f : 0.f;
	ParachuteAlpha = FMath::FInterpConstantTo(ParachuteAlpha, Target, DeltaSeconds, Target > 0.f ? 1.7f : 3.f);
	const bool bShow = ParachuteAlpha > 0.01f;
	if (Parachute->IsVisible() != bShow)
	{
		Parachute->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	// Grows out of a pack on the back (uniform scale about the harness), then sways and banks into turns.
	const float Open = FMath::InterpEaseOut(0.f, 1.f, ParachuteAlpha, 2.f);
	ParachuteRoot->SetRelativeScale3D(FVector(FMath::Lerp(0.08f, 1.f, Open)));
	const float T = GetWorld()->GetTimeSeconds();
	const FVector V = GetVelocity();
	const float Side = FVector::DotProduct(V.GetSafeNormal2D(), GetActorRightVector());
	ParachuteRoot->SetRelativeRotation(FRotator(3.f * FMath::Sin(T * 0.9f), 0.f, 4.f * FMath::Sin(T * 1.3f) - 10.f * Side));
}
