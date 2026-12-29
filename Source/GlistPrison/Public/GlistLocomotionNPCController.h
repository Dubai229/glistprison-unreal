#pragma once

#include "AIController.h"
#include "GlistLocomotionNPCController.generated.h"

/** Repeats the locomotion course for a placed pawn in the validation arena. */
UCLASS()
class GLISTPRISON_API AGlistLocomotionNPCController : public AAIController
{
    GENERATED_BODY()

public:
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    enum class EPhase : uint8 { Braking, Turning, Stance, Moving };
    void FinishLeg(bool bReached);

    FVector CourseOrigin = FVector::ZeroVector;
    FVector Goal = FVector::ZeroVector;
    EPhase Phase = EPhase::Braking;
    double PhaseTime = 0.0;
    int32 LegIndex = 0;
    FAIRequestID ActiveMove = FAIRequestID::InvalidRequest;
    float PeakSpeed = 0.f;
    bool bSawTurn = false;
    bool bSawCrouch = false;
};
