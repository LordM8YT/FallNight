// FallNight playtest: the Battle Royale soldier. Server-authoritative hitscan with simple lag compensation.

#pragma once

#include "CoreMinimal.h"
#include "FallNightCharacter.h"
#include "FNTypes.h"
#include "FNInventoryComponent.h"
#include "TimerManager.h"
#include "FNCharacter.generated.h"

class UFNHealthComponent;
class UFNInventoryComponent;
class UFNMovementComponent;
class AFNPickup;
class USkeletalMeshComponent;
class UAnimSequenceBase;
class UAnimMontage;
class UParticleSystem;
class USoundBase;

struct FFNPositionSample
{
	float Time = 0.f;
	FVector Location = FVector::ZeroVector;
	float HalfHeight = 0.f;
};

UCLASS()
class FALLNIGHT_API AFNCharacter : public AFallNightCharacter
{
	GENERATED_BODY()

public:
	AFNCharacter(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="FallNight") TObjectPtr<UFNHealthComponent> Health;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="FallNight") TObjectPtr<UFNInventoryComponent> Inventory;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="FallNight") TObjectPtr<USkeletalMeshComponent> WeaponMesh;
	/** Player skins (Synty BR figures on the UE4 mannequin skeleton). Index 0 is the default. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Skin") TArray<TSoftObjectPtr<USkeletalMesh>> Skins;
	/** The Synty figures ship without a physics asset; the UE4 mannequin one fits their skeleton (ragdoll on death). */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Skin") TObjectPtr<class UPhysicsAsset> RagdollPhysics;
	UPROPERTY(ReplicatedUsing=OnRep_SkinIndex) uint8 SkinIndex = 0;
	UFUNCTION() void OnRep_SkinIndex();
	void ApplySkin();

	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FName WeaponSocket = TEXT("WeaponSocket_R");
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FName MuzzleSocket = TEXT("Muzzle");
	/** Weapon on hand_r when the mesh has no WeaponSocket (Manny skeleton). Measured from the old soldier rig. */
	/** Gun in hand_r for the Animation Starter Pack rifle poses (rifle, SMG, sniper, shotgun): barrel level and forward in hip, ADS, jog and crouch. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FTransform WeaponGripOffset = FTransform(FRotator(-1.761f, 87.844f, 1.804f), FVector(-5.8898f, 4.6867f, 15.5803f));
	/** Gun in hand_r for the Lyra pistol poses (lowered 2026-12-09 so the grip sits in the fist). */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FTransform PistolGripOffset = FTransform(FRotator(-4.822f, 82.063f, 11.733f), FVector(-5.199f, 5.224f, 5.465f));
	/** Left wrist target per weapon, in weapon mesh space (X side, Y forward along the barrel, Z up). */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") TMap<FName, FVector> LeftHandGrips;
	/** Gun in hand_r per weapon id; falls back to WeaponGripOffset (PistolGripOffset for the pistol). Each Synty gun has its grip at a different spot. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") TMap<FName, FTransform> WeaponGrips;
	FTransform GetRightGrip(FName Id) const;
	/** Long guns in hip pose: the Starter Pack hip pose holds the right forearm right over the stock, so the stock went through the arm.
	 *  Swing the gun about the grip (stock towards the body and slightly down) while not aiming; ADS keeps the straight grip. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FRotator HipTilt = FRotator(0.f, 20.f, -6.f);
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FVector HipTiltPivot = FVector(-4.f, -1.f, -4.f);
	float HipTiltAlpha = 1.f;
	void UpdateWeaponTilt(float DeltaSeconds);
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") FVector LeftHandGripDefault = FVector(-4.f, 24.f, -6.f);
	float LeftHandIKAlphaSmoothed = 0.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|FX") TObjectPtr<UParticleSystem> MuzzleFX;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|FX") TObjectPtr<UParticleSystem> ImpactFX;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|FX") TObjectPtr<UParticleSystem> BloodFX;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|FX") TObjectPtr<USoundBase> FireSound;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> FireMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> FireADSMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> ReloadADSMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> ReloadMontage;

	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> PistolFireMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> PistolReloadMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> ShotgunFireMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> ShotgunReloadMontage;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") FName ActionSlot = TEXT("DefaultSlot");
	// Full-body loops (crouch, ladder) and hit reactions. DefaultSlot only drives the upper body in ABP_Rifle_FN.
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") FName FullBodySlot = TEXT("FullBody");
	/** Lower-body slot under the upper-body weapon layer: armed crouch plays here so the weapon pose stays in the hands. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") FName CrouchSlot = TEXT("Crouch");
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> CrouchIdleAnim;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> CrouchMoveAnim;
	/** Armed crouch (Animation Starter Pack): idle and walk forward / back / left / right, natural speed ~185 cm/s. */
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> CrouchIdleArmedAnim;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TArray<TObjectPtr<UAnimSequenceBase>> CrouchMoveArmedAnims;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> HitReactAnim;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Anim") TObjectPtr<UAnimSequenceBase> LadderClimbAnim;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Camera") float HipArmLength = 300.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Camera") float AimArmLength = 140.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Camera") float HipFOV = 90.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Camera") float AimFOV = 65.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") float MaxRewindSeconds = 0.3f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Weapon") float InteractRange = 300.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="FallNight") bool bIsAiming = false;

	/** Sky drop: true from a match spawn/respawn in the air until the first landing. Server sets it before the
	 *  pawn first replicates, so the owning client predicts the capped fall from its first move. */
	UPROPERTY(ReplicatedUsing=OnRep_Deploying, BlueprintReadOnly, Category="FallNight") bool bDeploying = false;
	UFUNCTION() void OnRep_Deploying();
	/** Server: start the sky drop (call right after spawning the pawn in the air). */
	void StartDeploy();
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Camera") float DeployArmLength = 650.f;
	UPROPERTY(EditDefaultsOnly, Category="FallNight|Deploy") float DeployAirControl = 1.f;
	/** Synty parachute shown over the player during the sky drop (cosmetic, every machine). */
	UPROPERTY(VisibleAnywhere, Category="FallNight|Deploy") TObjectPtr<USceneComponent> ParachuteRoot;
	UPROPERTY(VisibleAnywhere, Category="FallNight|Deploy") TObjectPtr<UStaticMeshComponent> Parachute;
	float ParachuteAlpha = 0.f;
	float ParachuteBaseScale = 1.f;
	void UpdateParachute(float DeltaSeconds);
	/** Local time of the last shot, for animation. */
	UPROPERTY(BlueprintReadOnly, Category="FallNight") float LastShotTime = -100.f;

	UFUNCTION(BlueprintPure, Category="FallNight") bool IsDead() const;
	/** Test helper (local player): aim on/off and crouch on/off, as if the keys were pressed. */
	void DebugSetPose(bool bAim, bool bCrouch);
	/** Test: tune the grips live (local only, not replicated). */
	void DebugSetGrip(FName Id, const FTransform& T);
	void DebugSetLeftGrip(FName Id, const FVector& V);
	void DebugSetHipTilt(const FRotator& R) { HipTilt = R; }
	void DebugSetSkin(int32 Index) { SkinIndex = static_cast<uint8>(FMath::Clamp(Index, 0, Skins.Num() - 1)); ApplySkin(); }
	/** Server: lobby skin choice (replicated through SkinIndex). */
	void SetSkinServer(int32 Index);
	/** Display names for the lobby skin picker, same order as Skins. */
	static FString SkinDisplayName(int32 Index);
	static constexpr int32 NumSkinChoices = 4;
	/** Test: log hand/finger bones in weapon space and the weapon's bounds. */
	void DebugDumpHands() const;
	UFUNCTION(BlueprintPure, Category="FallNight") bool HasWeaponEquipped() const;
	UFUNCTION(BlueprintPure, Category="FallNight") bool IsSprinting() const;
	UFUNCTION(BlueprintPure, Category="FallNight") bool IsHeadUnderWater() const;
	UPROPERTY(EditDefaultsOnly, Category="FallNight") float SeaLevel = 0.f;
	UFNMovementComponent* GetFNMovement() const;
	AFNPickup* GetFocusedPickup() const { return FocusedPickup.Get(); }
	class AFNLootChest* GetFocusedChest() const { return FocusedChest.Get(); }
	class AFNRadioTransmitter* GetFocusedRadio() const { return FocusedRadio.Get(); }
	/** Current spread in degrees for the crosshair. */
	float GetCurrentSpread() const;

	/** Test helper (owning client): aim at a point and pull the trigger once. */
	void DebugFireAt(const FVector& Target);
	/** Test: hold or release sprint, press reload (same paths as the keys). */
	void DebugSprint(bool bOn) { if (bOn) { OnSprintPressed(); } else { OnSprintReleased(); } }
	void DebugReload() { OnReloadPressed(); }
	void DebugInteract() { OnInteractPressed(); }
	/** Server: run the normal pickup path. */
	void DebugPickup(AFNPickup* Pickup);

	// ---- Server ----
	void ResetForMatch(bool bDamageEnabled);
	void GiveWeapon(FName WeaponId, int32 ReserveAmmo);
	/** Drops everything on the ground (on death). */
	void DropInventory();

	virtual void Tick(float DeltaSeconds) override;
	virtual void DoMove(float Right, float Forward) override;
	virtual void DoLook(float Yaw, float Pitch) override;
	/** Re-applies the player's key bindings (after a change in Settings). */
	void RebindGameplayKeys();
	/** Falling out of the world counts as a death in a match, and puts you back on a spawn in the lobby (the engine would just destroy the pawn). */
	virtual void FellOutOfWorld(const class UDamageType& DmgType) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PossessedBy(AController* NewController) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// Input (owning client).
	void OnFirePressed();
	void OnFireReleased();
	void OnAimPressed();
	void OnAimReleased();
	void OnReloadPressed();
	void OnInteractPressed();
	void OnSlot1();
	void OnSlot2();
	void OnSwapWeapon();
	void OnUseMed();
	void OnUseShield();
	void OnSprintPressed();
	void OnSprintReleased();
	void OnCrouchPressed();
	void SetAimingLocal(bool bAim);

	void TryFireLocal();
	void UpdateFocusedPickup();
	void UpdateCamera(float DeltaSeconds);
	void ComputePelletDirs(const FFNWeaponDef& Def, const FVector& Dir, int32 Seed, TArray<FVector>& OutDirs) const;

	UFUNCTION(Server, Reliable) void ServerFire(FVector_NetQuantize CameraStart, FVector_NetQuantizeNormal Direction, int32 Seed);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerEquipSlot(int32 Slot);
	UFUNCTION(Server, Reliable) void ServerUseItem(EFNInventoryAction Request);
	UFUNCTION(Server, Reliable) void ServerPickup(AFNPickup* Pickup);
	UFUNCTION(Server, Reliable) void ServerOpenChest(class AFNLootChest* Chest);
	UFUNCTION(Server, Reliable) void ServerSetAiming(bool bAim);
	UFUNCTION(Client, Unreliable) void ClientPickupFeedback();

	UFUNCTION(NetMulticast, Unreliable) void MulticastShotFX(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<bool>& HitPlayer, FName WeaponId);
	/** Hit reaction from a player's shot. Environment damage (storm, water) never calls this. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastHitReact();
	UFUNCTION(NetMulticast, Reliable) void MulticastDeath();

	void PlayShotFX(const FVector& Start, const TArray<FVector>& Ends, const TArray<bool>& HitPlayer, FName WeaponId);
	FVector GetMuzzleLocation() const;

	// Server hit registration.
	void RecordPosition();
	bool GetRewoundCapsule(float Time, FVector& OutLocation, float& OutHalfHeight) const;
	UFUNCTION() void HandleDied(AController* Killer, AActor* Victim, FName WeaponId, bool bHeadshot);
	void HandleInventoryChanged();
	void UpdateWeaponVisual();

	void ApplyDeployState();
	float DefaultAirControl = -1.f;

	void UpdateLoopAnims();
	// Pushes weapon type and aiming into the anim blueprint (IsArmed / IsPistol / IsShotgun / IsAiming / WeaponType).
	void PushAnimVars();
	UAnimSequenceBase* GetFireAnim() const;
	UAnimSequenceBase* GetReloadAnim() const;
	UFUNCTION() void HandleHealthChanged();
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> LoopAnim;
	FName LoopSlot;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> LoopMontage;
	float LastSeenHealth = -1.f;
	float LastSeenShield = 0.f;
	float StepDistance = 0.f;
	bool bLeftFoot = false;
	void UpdateFootsteps(float DeltaSeconds);

	TArray<FFNPositionSample> History;
	float ServerLastFireTime = -100.f;
	float LocalNextFireTime = 0.f;
	bool bTriggerHeld = false;
	bool bSemiAutoLatched = false;
	int32 CurrentRecoilShots = 0;
	FName ShownWeaponId;
	uint8 LastAction = 0;
	/** Pending "magazine in" sound; a new reload cancels the old one. */
	FTimerHandle ReloadSoundTimer;
	/** Short muzzle flash light, pulsing on every shot (cheap, no shadows). */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> MuzzleLight;
	float MuzzleLightUntil = 0.f;
	TWeakObjectPtr<AFNPickup> FocusedPickup;
	TWeakObjectPtr<class AFNLootChest> FocusedChest;
	TWeakObjectPtr<class AFNRadioTransmitter> FocusedRadio;
	float NextFocusCheck = 0.f;
};
