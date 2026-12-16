// FallNight playtest: CharacterMovement with predicted sprint and aim speeds.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FNMovementComponent.generated.h"

UCLASS()
class FALLNIGHT_API UFNMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UFNMovementComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight") float RunSpeed = 430.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight") float SprintSpeed = 620.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight") float AimSpeed = 260.f;

	/** Set on the owning client; carried to the server in the saved move flags. */
	uint8 bWantsToSprint : 1;
	uint8 bWantsToAim : 1;

	UFUNCTION(BlueprintPure, Category="FallNight") bool IsSprinting() const;
	UFUNCTION(BlueprintPure, Category="FallNight") bool IsOnLadder() const;
	class AFNLadder* GetLadder() const { return Ladder.Get(); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight") float LadderClimbSpeed = 220.f;

	/** Sky drop at match start / respawn: capped fall speed and fast, fully steerable glide until the first landing.
	 *  Set from AFNCharacter::bDeploying (replicated) on every machine, so client prediction and server agree. */
	bool bDeploying = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight|Deploy") float DeployFallSpeed = 1300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="FallNight|Deploy") float DeployGlideSpeed = 1500.f;

	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	virtual float GetMaxSpeed() const override;
	virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
	class AFNLadder* FindLadder() const;
	void LeaveLadder(const FVector& NewVelocity, EMovementMode Mode);
	TWeakObjectPtr<class AFNLadder> Ladder;
};

class FSavedMove_FN : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedSprint : 1;
	uint8 bSavedAim : 1;

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FNetworkPredictionData_Client_FN : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;
	explicit FNetworkPredictionData_Client_FN(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}
	virtual FSavedMovePtr AllocateNewMove() override;
};
