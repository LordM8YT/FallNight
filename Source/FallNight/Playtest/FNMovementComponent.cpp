#include "FNMovementComponent.h"

#include "FNLadder.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"

UFNMovementComponent::UFNMovementComponent()
{
	bWantsToSprint = false;
	bWantsToAim = false;
	MaxWalkSpeed = RunSpeed;
	MaxWalkSpeedCrouched = 220.f;
	NavAgentProps.bCanCrouch = true;
	MaxFlySpeed = LadderClimbSpeed;
	BrakingDecelerationFlying = 4000.f;
}

bool UFNMovementComponent::IsOnLadder() const
{
	return MovementMode == MOVE_Flying && Ladder.IsValid();
}

AFNLadder* UFNMovementComponent::FindLadder() const
{
	if (!CharacterOwner)
	{
		return nullptr;
	}
	TArray<AActor*> Found;
	CharacterOwner->GetOverlappingActors(Found, AFNLadder::StaticClass());
	return Found.Num() > 0 ? Cast<AFNLadder>(Found[0]) : nullptr;
}

void UFNMovementComponent::LeaveLadder(const FVector& NewVelocity, EMovementMode Mode)
{
	Ladder = nullptr;
	SetMovementMode(Mode);
	Velocity = NewVelocity;
}

void UFNMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	if (!CharacterOwner || !UpdatedComponent)
	{
		return;
	}
	// Runs inside PerformMovement on the owning client and again on the server for the same move,
	// so both sides agree on when the climb starts and ends.
	AFNLadder* Found = FindLadder();
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float FeetZ = UpdatedComponent->GetComponentLocation().Z - HalfHeight;

	if (IsOnLadder())
	{
		AFNLadder* L = Ladder.Get();
		const FVector Fwd = L->GetActorForwardVector();
		if (CharacterOwner->bPressedJump)
		{
			LeaveLadder(-Fwd * 250.f + FVector(0.f, 0.f, 150.f), MOVE_Falling);
		}
		else if (Found != L)
		{
			LeaveLadder(Velocity, MOVE_Falling);
		}
		else if (FeetZ > L->GetTopZ() - 10.f && Acceleration.Z >= 0.f)
		{
			// Over the top: step forward onto the platform.
			LeaveLadder(Fwd * 260.f + FVector(0.f, 0.f, 220.f), MOVE_Falling);
		}
		else if (Acceleration.Z < 0.f && FeetZ <= L->GetBottomZ() + 8.f)
		{
			LeaveLadder(FVector::ZeroVector, MOVE_Walking);
		}
		return;
	}

	if (Found && MovementMode != MOVE_Flying && FeetZ < Found->GetTopZ() - 40.f)
	{
		const FVector Toward = Acceleration.GetSafeNormal2D();
		if (FVector::DotProduct(Toward, Found->GetActorForwardVector()) > 0.55f)
		{
			Ladder = Found;
			SetMovementMode(MOVE_Flying);
			Velocity = FVector::ZeroVector;
		}
	}
}

bool UFNMovementComponent::IsSprinting() const
{
	return bWantsToSprint && !bWantsToAim && !IsCrouching() && IsMovingOnGround() && Velocity.SizeSquared2D() > 100.f;
}

float UFNMovementComponent::GetMaxSpeed() const
{
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		if (IsCrouching())
		{
			return MaxWalkSpeedCrouched;
		}
		if (bWantsToAim)
		{
			return AimSpeed;
		}
		if (bWantsToSprint)
		{
			return SprintSpeed;
		}
		return RunSpeed;
	}
	if (bDeploying && MovementMode == MOVE_Falling)
	{
		return DeployGlideSpeed;
	}
	return Super::GetMaxSpeed();
}

FVector UFNMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	FVector Result = Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);
	if (bDeploying)
	{
		Result.Z = FMath::Max(Result.Z, -DeployFallSpeed);
	}
	return Result;
}

void UFNMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToAim = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

FNetworkPredictionData_Client* UFNMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UFNMovementComponent* MutableThis = const_cast<UFNMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_FN(*this);
	}
	return ClientPredictionData;
}

void FSavedMove_FN::Clear()
{
	Super::Clear();
	bSavedSprint = false;
	bSavedAim = false;
}

uint8 FSavedMove_FN::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedSprint)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedAim)
	{
		Result |= FLAG_Custom_1;
	}
	return Result;
}

bool FSavedMove_FN::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_FN* Other = static_cast<const FSavedMove_FN*>(NewMove.Get());
	if (bSavedSprint != Other->bSavedSprint || bSavedAim != Other->bSavedAim)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_FN::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UFNMovementComponent* Move = Cast<UFNMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedSprint = Move->bWantsToSprint;
		bSavedAim = Move->bWantsToAim;
	}
}

void FSavedMove_FN::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UFNMovementComponent* Move = Cast<UFNMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedSprint;
		Move->bWantsToAim = bSavedAim;
	}
}

FSavedMovePtr FNetworkPredictionData_Client_FN::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_FN());
}
