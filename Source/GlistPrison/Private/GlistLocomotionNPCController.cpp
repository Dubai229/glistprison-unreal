#include "GlistLocomotionNPCController.h"

#include "GlistAnimInstance.h"
#include "GlistCharacter.h"
#include "GlistMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

namespace
{
enum class EGait : uint8 { Walk, Run, Sprint, Crouch };

struct FCourseLeg
{
    FVector Offset;
    EGait Gait;
    const TCHAR* Name;
};

// Offsets are measured from the two placed pawns, with each pawn in its own lane.
const FCourseLeg Course[] = {
    {{1075, 0, 100}, EGait::Walk, TEXT("walk_up_ramp")},
    {{75, 0, 0}, EGait::Run, TEXT("run_down_ramp")},
    {{-1100, 0, 0}, EGait::Sprint, TEXT("sprint")},
    {{-875, 0, 0}, EGait::Crouch, TEXT("crouch")},
    {{0, 0, 0}, EGait::Walk, TEXT("walk_home")},
};
}

void AGlistLocomotionNPCController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    auto* PawnCharacter = Cast<AGlistCharacter>(InPawn);
    if (!PawnCharacter) return;

    auto& Movement = *CastChecked<UGlistMovementComponent>(PawnCharacter->GetCharacterMovement());
    Movement.GetNavMovementProperties()->bUseAccelerationForPaths = true;
    GetPathFollowingComponent()->SetStopMovementOnFinish(false);
    CourseOrigin = Movement.GetActorFeetLocation();
    SetControlRotation(PawnCharacter->GetActorRotation());
    Phase = EPhase::Braking;
    PhaseTime = .75;
    LegIndex = 0;
    bSawTurn = false;
}

void AGlistLocomotionNPCController::OnUnPossess()
{
    ActiveMove = FAIRequestID::InvalidRequest;
    if (auto* PawnCharacter = Cast<AGlistCharacter>(GetPawn()))
    {
        auto* Movement = CastChecked<UGlistMovementComponent>(PawnCharacter->GetCharacterMovement());
        Movement->SetNavigationRunning(false);
        PawnCharacter->RequestSprint(false);
        PawnCharacter->UnCrouch();
    }
    ClearFocus(EAIFocusPriority::Gameplay);
    Super::OnUnPossess();
}

void AGlistLocomotionNPCController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PawnCharacter = Cast<AGlistCharacter>(GetPawn());
    if (!PawnCharacter || !HasAuthority()) return;

    auto& Movement = *CastChecked<UGlistMovementComponent>(PawnCharacter->GetCharacterMovement());
    const FCourseLeg& Leg = Course[LegIndex];
    const float Speed = PawnCharacter->GetVelocity().Size2D();
    PhaseTime = FMath::Max(0., PhaseTime - DeltaSeconds);

    if (Phase == EPhase::Moving)
    {
        PeakSpeed = FMath::Max(PeakSpeed, Speed);
        if (const auto* Anim = Cast<UGlistAnimInstance>(PawnCharacter->GetMesh()->GetAnimInstance()))
            bSawCrouch |= Anim->bCrouched && Speed > 10.f;
        return;
    }
    if (Phase == EPhase::Braking)
    {
        if (PhaseTime > 0. || Speed > 4.f || !Movement.IsMovingOnGround()) return;
        auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
        FNavLocation Projected;
        if (!Nav || !Nav->ProjectPointToNavigation(CourseOrigin + Leg.Offset, Projected,
            FVector(55, 55, 150), &Movement.GetNavAgentPropertiesRef()))
        {
            PhaseTime = 1.;
            return;
        }
        Goal = Projected.Location;
        PawnCharacter->UnCrouch();
        SetFocalPoint(Goal, EAIFocusPriority::Gameplay);
        Phase = EPhase::Turning;
        PhaseTime = 1.8;
        return;
    }
    if (Phase == EPhase::Turning)
    {
        if (const auto* Anim = Cast<UGlistAnimInstance>(PawnCharacter->GetMesh()->GetAnimInstance()))
            bSawTurn |= Anim->bTurnLeft || Anim->bTurnRight;
        const float GoalYaw = (Goal - PawnCharacter->GetActorLocation()).Rotation().Yaw;
        const float YawError = FMath::Abs(FMath::FindDeltaAngleDegrees(PawnCharacter->GetActorRotation().Yaw, GoalYaw));
        if (YawError > PawnCharacter->TurnInPlaceThreshold && PhaseTime > 0.) return;
        if (PawnCharacter->bBodyTurning && PhaseTime > 0.) return;

        if (Leg.Gait == EGait::Crouch) PawnCharacter->Crouch();
        Phase = EPhase::Stance;
        PhaseTime = Leg.Gait == EGait::Crouch ? .48 : .12;
        return;
    }
    if (PhaseTime > 0.) return;

    Movement.SetNavigationRunning(Leg.Gait == EGait::Run);
    PawnCharacter->RequestSprint(Leg.Gait == EGait::Sprint);
    ClearFocus(EAIFocusPriority::Gameplay);
    FAIMoveRequest Request(Goal);
    Request.SetUsePathfinding(true);
    Request.SetAllowPartialPath(false);
    Request.SetAcceptanceRadius(25.f);
    Request.SetReachTestIncludesAgentRadius(false);
    PeakSpeed = 0.f;
    bSawCrouch = false;
    const FPathFollowingRequestResult Result = MoveTo(Request);
    if (Result.Code == EPathFollowingRequestResult::RequestSuccessful)
    {
        Phase = EPhase::Moving;
        ActiveMove = Result.MoveId;
    }
    else
    {
        FinishLeg(Result.Code == EPathFollowingRequestResult::AlreadyAtGoal);
    }
}

void AGlistLocomotionNPCController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
    Super::OnMoveCompleted(RequestID, Result);
    if (ActiveMove.IsValid() && RequestID == ActiveMove)
        FinishLeg(Result.IsSuccess());
}

void AGlistLocomotionNPCController::FinishLeg(bool bReached)
{
    auto* PawnCharacter = Cast<AGlistCharacter>(GetPawn());
    if (!PawnCharacter) return;
    auto* Movement = CastChecked<UGlistMovementComponent>(PawnCharacter->GetCharacterMovement());
    if (FParse::Param(FCommandLine::Get(), TEXT("GlistNpcValidation")))
        UE_LOG(LogTemp, Display, TEXT("GLIST_NPC variant=%u leg=%s reached=%d speed=%.2f turn=%d crouch=%d"),
            PawnCharacter->CharacterVariant, Course[LegIndex].Name, bReached, PeakSpeed, bSawTurn, bSawCrouch);

    ActiveMove = FAIRequestID::InvalidRequest;
    Movement->SetNavigationRunning(false);
    PawnCharacter->RequestSprint(false);
    if (bReached) LegIndex = (LegIndex + 1) % UE_ARRAY_COUNT(Course);
    bSawTurn = false;
    Phase = EPhase::Braking;
    PhaseTime = .75;
}
