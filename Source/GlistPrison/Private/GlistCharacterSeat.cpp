#include "GlistCharacter.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
constexpr double SeatReach = 117.;
constexpr double CapsuleAboveSeat = 58.;
constexpr double HipAboveSeat = 14.;

struct FSeatLayout
{
    FName Mesh;
    int32 Count;
    double Spacing;
    double Depth;
    double Height;
    double FrontEdge;
    bool bBackless = false;
};

const FSeatLayout* GetSeatLayout(const AStaticMeshActor& Furniture)
{
    const UStaticMesh* Mesh = Furniture.GetStaticMeshComponent()->GetStaticMesh();
    if (!Mesh) return nullptr;
    // Measured in each mesh's local space. The surface height excludes the backrest and armrests.
    static const FSeatLayout Layouts[] = {
        {TEXT("SM_ForgottenComfort_LoungeWalkable"), 3, 54., 11., .5, 35.},
        {TEXT("Meshy_AI_Forgotten_Comfort_20260818_texture"), 3, 54., 11., .5, 35.},
        {TEXT("Meshy_AI_Vintage_Metal_Chair_20261213_texture"), 1, 0., -5., 13.7, 51.},
        {TEXT("Meshy_AI_Rustic_Workshop_Bench_20261213_texture"), 3, 56., 0., 20.7, 21.6, true},
        {TEXT("Meshy_AI_Industrial_Metal_Bench_20261211_texture"), 3, 56., 0., 16.9, 21.7, true},
        {TEXT("Meshy_AI_Silver_Waiting_Bench_20261116_texture"), 3, 61., 1., -3.9, 21.},
    };
    for (const FSeatLayout& Layout : Layouts)
        if (Mesh->GetFName() == Layout.Mesh) return &Layout;
    return nullptr;
}

struct FSeatChoice
{
    AStaticMeshActor* Furniture = nullptr;
    int32 Index = INDEX_NONE;
    FVector Cushion = FVector::ZeroVector;
    FVector Facing = FVector::ForwardVector;
    double DistanceSquared = 0.;
    double Score = TNumericLimits<double>::Max();
};

double GetSeatedKneeReach(const AGlistCharacter& Player)
{
    const auto* Body = Player.GetMesh();
    const int32 Knee = Body->GetBoneIndex(TEXT("mixamorig_LeftLeg"));
    const auto* Mesh = Body->GetSkeletalMeshAsset();
    if (!Mesh || Knee == INDEX_NONE) return 33.;
    const auto& Pose = Mesh->GetRefSkeleton().GetRefBonePose();
    if (!Pose.IsValidIndex(Knee)) return 33.;
    const double ThighLength = Pose[Knee].GetTranslation().Size() * Body->GetComponentScale().Z;
    // The short-legged inmate sits with a steeper knee bend so his shoes reach the floor.
    return ThighLength * (Player.CharacterVariant == 0 ? .84 : .96);
}

template <typename FIsOccupied>
void ChooseOnFurniture(const AGlistCharacter& Player, AStaticMeshActor& Furniture, const FRotator& View,
    const FIsOccupied& IsOccupied, FSeatChoice& Choice)
{
    const FSeatLayout* Layout = GetSeatLayout(Furniture);
    if (!Layout) return;
    const FTransform& Frame = Furniture.GetStaticMeshComponent()->GetComponentTransform();
    const FVector Position = Player.GetActorLocation();
    const FVector Eye = Player.GetPawnViewLocation();
    const FVector Forward = Frame.TransformVector(FVector::RightVector).GetSafeNormal2D();
    const double FrontDistance = (Layout->FrontEdge - Layout->Depth) * FMath::Abs(Frame.GetScale3D().Y);
    const double Shift = FMath::Clamp(FrontDistance + 5. - GetSeatedKneeReach(Player), 0., FMath::Max(0., FrontDistance - 8.));
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistSeatSight), true, &Player);
    for (int32 Index = 0; Index < Layout->Count; ++Index)
    {
        if (IsOccupied(Furniture, Index)) continue;
        const double Across = (Index - (Layout->Count - 1) * .5) * Layout->Spacing;
        const FVector SeatCenter = Frame.TransformPosition(FVector(Across, Layout->Depth, Layout->Height));
        const bool bOtherSide = Layout->bBackless && FVector::DotProduct(Position - SeatCenter, Forward) < 0.;
        const FVector Facing = bOtherSide ? -Forward : Forward;
        const FVector Cushion = SeatCenter + Facing * Shift;
        const double DistanceSquared = FVector::DistSquared2D(Position, Cushion);
        if (DistanceSquared > FMath::Square(SeatReach) || FMath::Abs(Position.Z - Cushion.Z) > 85.) continue;
        const FVector Anchor = Cushion + FVector(0., 0., 24.);
        const double Alignment = FVector::DotProduct(View.Vector(), (Anchor - Eye).GetSafeNormal());
        const double Score = DistanceSquared + (1. - Alignment) * 9500.;
        if (Alignment < .45 || Score >= Choice.Score) continue;
        FHitResult Hit;
        if (Player.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Anchor, ECC_Visibility, Query)
            && Hit.GetActor() != &Furniture) continue;
        Choice = {&Furniture, Index, Cushion, Facing, DistanceSquared, Score};
    }
}
}

bool AGlistCharacter::CanChooseSeat() const
{
    return !IsSeated() && !PullUpBar && !IsSleeping() && !bIsCrouched && Health > 0.f
        && GetCharacterMovement()->IsMovingOnGround() && SeatAnimationAssets.IsValidIndex(CharacterVariant);
}

AStaticMeshActor* AGlistCharacter::FindSeat(FVector& OutAnchor, double& OutDistanceSquared) const
{
    if (!CanChooseSeat()) return nullptr;
    const FRotator View = Controller ? Controller->GetControlRotation() : GetActorRotation();
    const auto IsOccupied = [this](const AStaticMeshActor& Furniture, int32 Index)
    {
        for (TActorIterator<AGlistCharacter> It(GetWorld()); It; ++It)
            if (It->SeatedFurniture == &Furniture && It->OccupiedSeat == Index) return true;
        return false;
    };
    FSeatChoice Choice;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) > FMath::Square(360.)) continue;
        ChooseOnFurniture(*this, **It, View, IsOccupied, Choice);
    }
    if (!Choice.Furniture) return nullptr;
    OutAnchor = Choice.Cushion + FVector(0., 0., 35.);
    OutDistanceSquared = Choice.DistanceSquared;
    return Choice.Furniture;
}

bool AGlistCharacter::TrySit(AStaticMeshActor& Furniture, const FRotator& View)
{
    if (!CanChooseSeat()) return false;
    FSeatChoice Choice;
    ChooseOnFurniture(*this, Furniture, View, [this](const AStaticMeshActor& Target, int32 Index)
    {
        for (TActorIterator<AGlistCharacter> It(GetWorld()); It; ++It)
            if (It->SeatedFurniture == &Target && It->OccupiedSeat == Index) return true;
        return false;
    }, Choice);
    if (!Choice.Furniture || !SeatAnimationAssets[CharacterVariant].LoadSynchronous()) return false;

    SeatApproach = GetActorLocation();
    StandingSeatYaw = GetActorRotation().Yaw;
    SeatedFurniture = &Furniture;
    OccupiedSeat = Choice.Index;
    OnRep_SeatedFurniture();
    const FRotator Facing = Choice.Facing.Rotation();
    SetActorLocationAndRotation(Choice.Cushion + FVector(0., 0., CapsuleAboveSeat), Facing,
        false, nullptr, ETeleportType::TeleportPhysics);
    if (Controller)
    {
        if (IsLocallyControlled()) Controller->SetControlRotation(Facing);
        else Controller->ClientSetRotation(Facing, true);
    }
    ForceNetUpdate();
    return true;
}

void AGlistCharacter::LeaveSeat()
{
    const auto* Capsule = GetCapsuleComponent();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
    const FCollisionQueryParams Clearance(SCENE_QUERY_STAT(GlistSeatExit), false, this);
    FCollisionQueryParams Path = Clearance;
    Path.AddIgnoredActor(SeatedFurniture.Get());
    const FVector Position = GetActorLocation();
    const FVector Forward = GetActorForwardVector();
    const FVector Side = GetActorRightVector();
    // Table chairs often have a free side even if the table blocks the space directly in front.
    const FVector Candidates[] = {SeatApproach, Position + Forward * 108., Position + Side * 91.,
        Position - Side * 91., Position - Forward * 108., Position + Forward * 125. + Side * 68.,
        Position + Forward * 125. - Side * 68.};
    for (const FVector& Candidate : Candidates)
    {
        FHitResult Floor;
        const FVector Above(Candidate.X, Candidate.Y, Position.Z + 8.);
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Above, Above - FVector(0., 0., 175.), ECC_Pawn, Clearance)
            || Floor.Normal.Z < GetCharacterMovement()->GetWalkableFloorZ()
            || Floor.GetActor() == SeatedFurniture || Cast<APawn>(Floor.GetActor())) continue;
        const FVector Exit = Floor.ImpactPoint + FVector(0., 0., HalfHeight + 2.5);
        if (GetWorld()->OverlapBlockingTestByChannel(Exit, FQuat::Identity, ECC_Pawn, Shape, Clearance)
            || GetWorld()->LineTraceTestByChannel(Position, Exit, ECC_Visibility, Path)) continue;
        SetActorLocationAndRotation(Exit, FRotator(0.f, StandingSeatYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
        SeatedFurniture = nullptr;
        OccupiedSeat = INDEX_NONE;
        OnRep_SeatedFurniture();
        ForceNetUpdate();
        return;
    }
}

void AGlistCharacter::OnRep_SeatedFurniture()
{
    if (IsSeated() == bSeatPoseActive) return;
    auto* Body = GetMesh();
    auto* Move = GetCharacterMovement();
    auto* Capsule = GetCapsuleComponent();
    bSeatPoseActive = IsSeated();
    if (bSeatPoseActive)
    {
        StopJumping();
        RequestSprint(false);
        RestoreBodyTurn(false, GetActorRotation().Yaw, 0.f);
        Move->StopMovementImmediately();
        Move->DisableMovement();
        StandingSeatCollision = Capsule->GetCollisionEnabled();
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        StandingMeshTransform = Body->GetRelativeTransform();
        StandingAnimClass = Body->GetAnimClass();
        Body->SetRelativeLocation(FVector(0., 0., (HipAboveSeat - CapsuleAboveSeat) / GetActorScale3D().Z));
        if (SeatAnimationAssets.IsValidIndex(CharacterVariant))
            if (auto* Idle = SeatAnimationAssets[CharacterVariant].LoadSynchronous()) Body->PlayAnimation(Idle, true);
    }
    else
    {
        Body->SetRelativeTransform(StandingMeshTransform);
        Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        Body->SetAnimInstanceClass(StandingAnimClass);
        Capsule->SetCollisionEnabled(StandingSeatCollision);
        if (Move->MovementMode == MOVE_None) Move->SetMovementMode(MOVE_Falling);
    }
}
