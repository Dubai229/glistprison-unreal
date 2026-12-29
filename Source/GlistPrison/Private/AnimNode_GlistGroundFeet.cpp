#include "AnimNode_GlistGroundFeet.h"
#include "GlistAnimInstance.h"
#include "GlistCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TwoBoneIK.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FAnimNode_GlistGroundFeet::FAnimNode_GlistGroundFeet()
{
    Feet[0].BoneName=TEXT("mixamorig_LeftFoot"); Feet[1].BoneName=TEXT("mixamorig_RightFoot");
    Knees[0].BoneName=TEXT("mixamorig_LeftLeg"); Knees[1].BoneName=TEXT("mixamorig_RightLeg");
    Thighs[0].BoneName=TEXT("mixamorig_LeftUpLeg"); Thighs[1].BoneName=TEXT("mixamorig_RightUpLeg");
    RightArm.BoneName = TEXT("mixamorig_RightArm");
    RightForearm.BoneName = TEXT("mixamorig_RightForeArm");
    RightHand.BoneName = TEXT("mixamorig_RightHand");
}
void FAnimNode_GlistGroundFeet::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_SkeletalControlBase::Initialize_AnyThread(Context);
    bHaveInputPose=false;
    StrideScale=1.f;
    bMeasuredStride=false;
    PreviousContact[0]=PreviousContact[1]=0.f;
    ReachWeight = 0.f;
    for(int32 I=0;I<2;++I) { AppliedOffsets[I]=GroundOffsets[I]=0; AppliedTilts[I]=FQuat::Identity;bPlanted[I]=false;PlantOffsets[I]=FVector::ZeroVector; }
}
void FAnimNode_GlistGroundFeet::InitializeBoneReferences(const FBoneContainer& Bones)
{
    for(int32 I=0;I<2;++I) { Feet[I].Initialize(Bones); Knees[I].Initialize(Bones); Thighs[I].Initialize(Bones); }
    RightArm.Initialize(Bones);
    RightForearm.Initialize(Bones);
    RightHand.Initialize(Bones);
}
bool FAnimNode_GlistGroundFeet::IsValidToEvaluate(const USkeleton*,const FBoneContainer& Bones)
{
    for(int32 I=0;I<2;++I) if(!Feet[I].IsValidToEvaluate(Bones)||!Knees[I].IsValidToEvaluate(Bones)||!Thighs[I].IsValidToEvaluate(Bones)) return false;
    return true;
}
void FAnimNode_GlistGroundFeet::PreUpdate(const UAnimInstance* Instance)
{
    const AGlistCharacter* Character=Cast<AGlistCharacter>(Instance->TryGetPawnOwner());
    const USkeletalMeshComponent* Mesh=Instance->GetSkelMeshComponent();
    auto* Anim=const_cast<UGlistAnimInstance*>(Cast<UGlistAnimInstance>(Instance));
    if(!Character||!Mesh||!Anim) { bGrounded=false; ReachWeight=0.f; return; }
    MeshToWorld=Mesh->GetComponentTransform();
    ReachWeight = Character->GetInteractionReach();
    if (ReachWeight > UE_KINDA_SMALL_NUMBER)
    {
        ReachTarget = MeshToWorld.InverseTransformPosition(Character->GetInteractionTarget());
        ReachElbowDirection = MeshToWorld.InverseTransformVectorNoScale(
            Character->GetActorRightVector() - FVector::UpVector * .7);
    }
    DeltaTime=FMath::Clamp(Character->GetWorld()->GetDeltaSeconds(),0.f,.05f);
    bGrounded=Anim->bEnableFootIK && Character->GetCharacterMovement()->IsMovingOnGround() && !Character->GetPullUpBar() && !Character->IsSleeping();
    GroundContactWeight = Anim->GroundContactWeight;
    bIdle=Anim->Speed<8.f && (Anim->bGround||Anim->bCrouched);
    bTurning=Anim->bTurnLeft||Anim->bTurnRight;
    if (bGrounded && !bTurning && !Anim->bCrouched && Anim->bGround && bMeasuredStride && Anim->Speed>35.f)
        Anim->ContactRateTarget=FMath::Clamp(Anim->PlaybackRate*EvaluatedSpeedRatio,.85f,1.18f);
    else
        Anim->ContactRateTarget=FMath::FInterpTo(Anim->ContactRateTarget,1.f,DeltaTime,4.f);
    TravelSpeed=Character->GetVelocity().Size2D();
    TravelDirectionCS=MeshToWorld.InverseTransformVectorNoScale(Character->GetVelocity().GetSafeNormal2D());
    const FVector Location=Character->GetActorLocation();
    if(FVector::DistSquared(Location,LastLocation)>FMath::Square(100.f))
    {
        bHaveInputPose=false;
        StrideScale=1.f;
        bMeasuredStride=false;
        PreviousContact[0]=PreviousContact[1]=0.f;
        for(int32 I=0;I<2;++I) { AppliedOffsets[I]=0; AppliedTilts[I]=FQuat::Identity;bPlanted[I]=false;PlantOffsets[I]=FVector::ZeroVector; }
    }
    LastLocation=Location;
    const auto& Floor=Character->GetCharacterMovement()->CurrentFloor;
    const float BaseZ=Floor.IsWalkableFloor() ? Floor.HitResult.ImpactPoint.Z : Location.Z-Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    for(int32 I=0;I<2;++I)
    {
        GroundOffsets[I]=0; GroundNormals[I]=FVector::UpVector;
        if(bGrounded && bHaveInputPose)
        {
            // Only last frame's PRE-IK footprint is used for a game-thread terrain query.
            // The effector and knee are always taken from this frame's incoming pose below.
            const FVector Probe=MeshToWorld.TransformPosition(UnsolvedFeet[I]);
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(GlistTerrainFeet),false,Character);
            if(Character->GetWorld()->LineTraceSingleByChannel(Hit,FVector(Probe.X,Probe.Y,BaseZ+35),FVector(Probe.X,Probe.Y,BaseZ-45),ECC_Visibility,Params) && Character->GetCharacterMovement()->IsWalkable(Hit))
            {
                const float Height=Hit.ImpactPoint.Z-BaseZ;
                // Dead zone: a flat floor must leave the authored gait untouched.
                GroundOffsets[I]=FMath::Abs(Height)>1.f ? FMath::Clamp(Height,-28.f,28.f) : 0.f;
                GroundNormals[I]=Hit.ImpactNormal;
            }
        }
    }
    // Diagnostics only; graph no longer consumes previous-frame solved foot targets.
    Anim->LeftIKAlpha=bGrounded ? GroundContactWeight : 0.f; Anim->RightIKAlpha=Anim->LeftIKAlpha;
    Anim->LeftFootRotation=AppliedTilts[0].Rotator(); Anim->RightFootRotation=AppliedTilts[1].Rotator();
    Anim->PelvisTranslation=FVector::ZeroVector;
    bDebugTest=FParse::Param(FCommandLine::Get(),TEXT("GlistMovementTest"));
}
void FAnimNode_GlistGroundFeet::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output,TArray<FBoneTransform>& Transforms)
{
    float MaxCorrection=0.f;
    const FBoneContainer& Bones=Output.Pose.GetPose().GetBoneContainer();
    const FName Curves[2]={TEXT("FootPlant_L"),TEXT("FootPlant_R")};
    // Mixamo has deform feet rather than dedicated IK-foot bones. Estimate stance travel from
    // the incoming (not previously solved) pose and warp the stride along actual movement.
    float StanceSpeed=0.f, StanceWeight=0.f;
    if(bHaveInputPose && bGrounded && !bTurning && TravelSpeed>25.f && DeltaTime>UE_SMALL_NUMBER)
    {
        for(int32 I=0;I<2;++I)
        {
            const float Contact=Output.Curve.Get(Curves[I]);
            if(Contact<.7f || PreviousContact[I]<.7f) continue;
            const FVector Position=Output.Pose.GetComponentSpaceTransform(Feet[I].GetCompactPoseIndex(Bones)).GetLocation();
            const FVector Delta=MeshToWorld.TransformVector(Position-UnsolvedFeet[I]);
            const float Projected=-FVector::DotProduct(Delta,MeshToWorld.TransformVectorNoScale(TravelDirectionCS))/DeltaTime;
            if(Projected>20.f && Projected<TravelSpeed*3.f){StanceSpeed+=Projected;StanceWeight+=1.f;}
        }
    }
    const float TargetStride=StanceWeight>0.f ? FMath::Clamp(TravelSpeed/(StanceSpeed/StanceWeight),.85f,1.18f) : 1.f;
    bMeasuredStride=StanceWeight>0.f;
    EvaluatedSpeedRatio=bMeasuredStride ? FMath::Clamp(TravelSpeed/(StanceSpeed/StanceWeight),.8f,1.25f) : 1.f;
    StrideScale=FMath::FInterpTo(StrideScale,TargetStride,DeltaTime,bMeasuredStride ? 7.f : 3.f);
    for(int32 I=0;I<2;++I)
    {
        const auto FootIndex=Feet[I].GetCompactPoseIndex(Bones), KneeIndex=Knees[I].GetCompactPoseIndex(Bones), ThighIndex=Thighs[I].GetCompactPoseIndex(Bones);
        FTransform Foot=Output.Pose.GetComponentSpaceTransform(FootIndex);
        FTransform Knee=Output.Pose.GetComponentSpaceTransform(KneeIndex);
        FTransform Thigh=Output.Pose.GetComponentSpaceTransform(ThighIndex);
        UnsolvedFeet[I]=Foot.GetLocation();
        PreviousContact[I]=Output.Curve.Get(Curves[I]);
        const float Contact=bGrounded ? GroundContactWeight * (bIdle && !bTurning ? 1.f : FMath::Clamp(Output.Curve.Get(Curves[I]),0.f,1.f)) : 0.f;
        AppliedOffsets[I]=FMath::FInterpTo(AppliedOffsets[I],GroundOffsets[I]*Contact,DeltaTime,12.f);
        const FVector UpCS=MeshToWorld.InverseTransformVector(FVector::UpVector);
        // A short, bounded world-space plant stops contact feet drifting during acceleration.
        // Anchors come only from the unsolved animation; release on take-off, turning or a new swing.
        FVector PlantDelta=FVector::ZeroVector;
        const FVector StrideOffset=bGrounded && !bTurning ? TravelDirectionCS * FVector::DotProduct(Foot.GetLocation()-Thigh.GetLocation(),TravelDirectionCS)*(StrideScale-1.f) : FVector::ZeroVector;
        const FVector WorldFoot=MeshToWorld.TransformPosition(Foot.GetLocation()+StrideOffset);
        if (!bGrounded || bTurning || Contact < .35f)
        {
            bPlanted[I] = false;
        }
        else if (!bPlanted[I] && Contact > .55f)
        {
            PlantWorld[I] = WorldFoot;
            bPlanted[I] = true;
        }
        if(bPlanted[I])
        {
            FVector Delta = PlantWorld[I] - WorldFoot;
            Delta.Z = 0.f;
            const float Distance = Delta.Size2D();
            // Slide the anchor only by the excess when a transition pulls the ankle outside
            // its correction range. Releasing it immediately makes the foot jump to the clip.
            const float MaxLockDistance = FMath::GetMappedRangeValueClamped(
                FVector2D(50.f, 380.f), FVector2D(20.f, 40.f), TravelSpeed);
            const FVector ClampedDelta = Delta.GetClampedToMaxSize(MaxLockDistance);
            if (Distance > MaxLockDistance)
                PlantWorld[I] += ClampedDelta - Delta;
            const float ContactWeight = FMath::SmoothStep(.35f, .77f, Contact);
            PlantDelta = MeshToWorld.InverseTransformVector(ClampedDelta) * ContactWeight;
        }
        PlantOffsets[I]=bPlanted[I] ? PlantDelta : FMath::VInterpTo(PlantOffsets[I],FVector::ZeroVector,DeltaTime,32.f);
        const FVector Desired=Foot.GetLocation()+StrideOffset+UpCS*AppliedOffsets[I]+PlantOffsets[I];
        const float Reach = FVector::Distance(Thigh.GetLocation(),Knee.GetLocation())+FVector::Distance(Knee.GetLocation(),Foot.GetLocation());
        const FVector Target=Thigh.GetLocation()+(Desired-Thigh.GetLocation()).GetClampedToMaxSize(Reach*.995f);
        // Preserve the animated bend plane. Never invent a knee pole from a solved knee.
        const FVector Limb=(Foot.GetLocation()-Thigh.GetLocation()).GetSafeNormal();
        const FVector Bend=FVector::VectorPlaneProject(Knee.GetLocation()-Thigh.GetLocation(),Limb).GetSafeNormal();
        if((FMath::Abs(AppliedOffsets[I])>.01f||!PlantOffsets[I].IsNearlyZero(.01f)||!StrideOffset.IsNearlyZero(.01f)) && !Bend.IsNearlyZero())
        {
            AnimationCore::SolveTwoBoneIK(Thigh,Knee,Foot,Knee.GetLocation()+Bend*50.f,Target,false,1.f,1.f);
            Transforms.Emplace(ThighIndex,Thigh); Transforms.Emplace(KneeIndex,Knee);
        }
        const float Angle=FMath::Acos(FMath::Clamp(GroundNormals[I].Z,-1.f,1.f));
        const float TiltWeight=Angle>UE_SMALL_NUMBER ? FMath::Min(1.f,FMath::DegreesToRadians(20.f)/Angle)*Contact : 0.f;
        const FQuat WorldTilt=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenNormals(FVector::UpVector,GroundNormals[I]),TiltWeight);
        const FQuat TargetTilt=MeshToWorld.GetRotation().Inverse()*WorldTilt*MeshToWorld.GetRotation();
        AppliedTilts[I]=FQuat::Slerp(AppliedTilts[I],TargetTilt,FMath::Clamp(DeltaTime*12.f,0.f,1.f)).GetNormalized();
        Foot.SetRotation((AppliedTilts[I]*Foot.GetRotation()).GetNormalized());
        MaxCorrection=FMath::Max(MaxCorrection,float(FVector::Distance(Foot.GetLocation(),UnsolvedFeet[I])));
        if(!Foot.ContainsNaN()) Transforms.Emplace(FootIndex,Foot);
    }
    bHaveInputPose=true;
    DebugTime+=DeltaTime;
    if(bDebugTest && DebugTime>.5f)
    {
        DebugTime=0.f;
        UE_LOG(LogTemp,Display,TEXT("GLIST_FEET_POSE grounded=%d flat=%d correction=%.4f offsets=%.3f/%.3f"),bGrounded,FMath::Abs(GroundOffsets[0])+FMath::Abs(GroundOffsets[1])<.01f,MaxCorrection,AppliedOffsets[0],AppliedOffsets[1]);
    }
    ApplyInteractionReach(Output, Transforms);
    Transforms.Sort([](const FBoneTransform& A,const FBoneTransform& B){return A.BoneIndex<B.BoneIndex;});
}

void FAnimNode_GlistGroundFeet::ApplyInteractionReach(
    FComponentSpacePoseContext& Output, TArray<FBoneTransform>& Transforms) const
{
    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    if (ReachWeight <= UE_KINDA_SMALL_NUMBER || !RightArm.IsValidToEvaluate(Bones)
        || !RightForearm.IsValidToEvaluate(Bones) || !RightHand.IsValidToEvaluate(Bones))
        return;

    const auto ArmIndex = RightArm.GetCompactPoseIndex(Bones);
    const auto ElbowIndex = RightForearm.GetCompactPoseIndex(Bones);
    const auto HandIndex = RightHand.GetCompactPoseIndex(Bones);
    FTransform Arm = Output.Pose.GetComponentSpaceTransform(ArmIndex);
    FTransform Elbow = Output.Pose.GetComponentSpaceTransform(ElbowIndex);
    FTransform Hand = Output.Pose.GetComponentSpaceTransform(HandIndex);
    const FQuat WristFromElbow = Elbow.GetRotation().Inverse() * Hand.GetRotation();
    const FVector Shoulder = Arm.GetLocation();
    const double Length = FVector::Distance(Shoulder, Elbow.GetLocation())
        + FVector::Distance(Elbow.GetLocation(), Hand.GetLocation());
    // Reach toward the contact point without stretching the rig or pushing the wrist through the door.
    const FVector Direction = ReachTarget - Shoulder;
    if (Direction.IsNearlyZero() || Length < 1.f) return;
    const FVector Contact = Shoulder + Direction.GetSafeNormal()
        * FMath::Clamp(Direction.Size() - 6.0, Length * .18, Length * .94);
    const FVector Target = FMath::Lerp(Hand.GetLocation(), Contact, ReachWeight);
    const FVector Pole = Shoulder + ReachElbowDirection * Length;
    AnimationCore::SolveTwoBoneIK(Arm, Elbow, Hand, Pole, Target, false, 1.f, 1.f);
    Hand.SetRotation((Elbow.GetRotation() * WristFromElbow).GetNormalized());
    Transforms.Emplace(ArmIndex, Arm);
    Transforms.Emplace(ElbowIndex, Elbow);
    Transforms.Emplace(HandIndex, Hand);
}
