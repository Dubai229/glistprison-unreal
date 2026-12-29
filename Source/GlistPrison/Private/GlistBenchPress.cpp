#include "GlistBenchPress.h"

#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GlistCharacter.h"
#include "GlistActionAudio.h"
#include "EngineUtils.h"

namespace
{
constexpr float RackClearance = 13.f;
constexpr float PressForwardOffset = 25.f;
constexpr float PressLowerOffset = -14.f;
}

AGlistBenchPress::AGlistBenchPress()
{
    UseRadius = 200.f;
    GripHalfSpan = 29.f;
    ShaftCollision=CreateDefaultSubobject<UBoxComponent>(TEXT("ShaftCollision"));
    ShaftCollision->SetupAttachment(GetRootComponent());
    ShaftCollision->SetBoxExtent(FVector(2.4f,98.f,2.4f));
    ShaftCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ShaftCollision->SetCollisionObjectType(ECC_WorldDynamic);
    ShaftCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    ShaftCollision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
}

void AGlistBenchPress::BeginPlay()
{
    Super::BeginPlay();
    if (const AActor* Equipment = GetAttachParentActor())
    {
        TInlineComponentArray<USceneComponent*> Parts(Equipment);
        for (USceneComponent* Part : Parts)
        {
            const FName Name = Part->GetFName();
            if (Name == TEXT("BarbellMesh")) Barbell = Cast<UStaticMeshComponent>(Part);
            else if (Name == TEXT("BarbellRest")) Rest = Part;
            else if (Name == TEXT("BarbellTop")) Top = Part;
            else if (Name == TEXT("BarbellBottom")) Bottom = Part;
            else if (Name == TEXT("PlayerPosition")) Pad = Part;
        }
    }
    if (Barbell && Rest && Top && Bottom && Pad)
    {
        Barbell->SetMobility(EComponentMobility::Movable);
        // The large inner plates must sit outside the rack. Extend only the axis of the shaft.
        FVector Scale = Barbell->GetRelativeScale3D();
        Scale.X *= 1.18;
        Barbell->SetRelativeScale3D(Scale);
        ShaftCollision->SetWorldLocation(GetBarCenter());
        ShaftCollision->SetWorldRotation(GetActorRotation());
    }
    OnOccupantChanged();
}

void AGlistBenchPress::OnOccupantChanged()
{
    const bool bOccupied=IsOccupied();
    // The thin shaft blocks movement at rest; posing on the bench must never push a capsule.
    ShaftCollision->SetCollisionEnabled(bOccupied?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryOnly);
    if(bOccupied&&!bWasOccupied&&HasAuthority())MulticastBenchSound(TEXT("LandMetal1"),.19f);
    bWasOccupied=bOccupied;
    if(bOccupied){bRackSoundPlayed=false;bPreparationBreathPlayed=false;bEffortBreathPlayed=false;LastBreathTime=-100.f;}
    SetActorTickEnabled(Barbell && (IsOccupied() || Unrack > 0.f));
}

void AGlistBenchPress::MulticastBenchSound_Implementation(FName Name,float Volume)
{
    GlistAudio::Play(GetWorld(),Name,GetBarCenter(),Volume);
}

bool AGlistBenchPress::IsReadyToLift() const
{
    return Unrack >= 1.f;
}

bool AGlistBenchPress::FindMountPosition(const AGlistCharacter& Player, FVector& Mount) const
{
    if (!Barbell || !Rest || !Top || !Bottom || !Pad)
        return false;
    // The capsule stays at the clear approach point. Only the exercise pose moves onto the seat.
    Mount = Player.GetActorLocation();
    return true;
}

FRotator AGlistBenchPress::GetMountFacing(const FVector&) const
{
    return GetActorRotation();
}

FVector AGlistBenchPress::GetUseLocation() const
{
    return GetActorLocation();
}

FVector AGlistBenchPress::GetPadLocation() const
{
    return Pad ? Pad->GetComponentLocation() : GetActorLocation();
}

FVector AGlistBenchPress::GetBarCenter() const
{
    return Barbell ? Barbell->GetComponentLocation() : GetActorLocation();
}

FVector AGlistBenchPress::GetPressBottom() const
{
    const FVector Origin = Bottom ? Bottom->GetComponentLocation() : GetActorLocation();
    return Origin + GetActorForwardVector() * PressForwardOffset - FVector(0, 0, PressLowerOffset);
}

FVector AGlistBenchPress::GetGripPoint(const AGlistCharacter& Player, bool bRight) const
{
    const TCHAR* Wrist=bRight?TEXT("mixamorig_RightHand"):TEXT("mixamorig_LeftHand");
    const TCHAR* Knuckle=bRight?TEXT("mixamorig_RightHandMiddle1"):TEXT("mixamorig_LeftHandMiddle1");
    const double PalmLength=FVector::Distance(Player.GetMesh()->GetBoneLocation(Wrist),Player.GetMesh()->GetBoneLocation(Knuckle));
    const FVector PalmDirection=(FVector::UpVector+GetActorForwardVector()*.1).GetSafeNormal();
    return GetBarCenter()+GetActorRightVector()*(bRight?GripHalfSpan:-GripHalfSpan)
        -PalmDirection*PalmLength-GetActorForwardVector()*4.5-FVector::UpVector*3.4;
}

void AGlistBenchPress::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Barbell || !Rest || !Top || !Bottom)
        return;

    Unrack = FMath::FInterpConstantTo(Unrack, IsOccupied() ? 1.f : 0.f, DeltaSeconds, 1.4f);
    VisibleProgress = FMath::FInterpConstantTo(VisibleProgress, GetProgress(), DeltaSeconds, 2.8f);
    const FVector BottomLocation = GetPressBottom();
    FVector TopLocation = BottomLocation + (Top->GetComponentLocation() - Bottom->GetComponentLocation()).GetClampedToMaxSize(MaxPressTravel);
    if(IsOccupied())for(TActorIterator<AGlistCharacter> It(GetWorld());It;++It)if(It->GetPullUpBar()==this)
    {
        // Keep the higher chest clearance without stretching a shorter character's arms at lockout.
        for(const TCHAR* Side:{TEXT("Left"),TEXT("Right")})
        {
            auto* Mesh=It->GetMesh();
            const FVector Shoulder=Mesh->GetBoneLocation(FName(*FString::Printf(TEXT("mixamorig_%sArm"),Side)));
            const FVector Elbow=Mesh->GetBoneLocation(FName(*FString::Printf(TEXT("mixamorig_%sForeArm"),Side)));
            const FVector Wrist=Mesh->GetBoneLocation(FName(*FString::Printf(TEXT("mixamorig_%sHand"),Side)));
            const FVector Target=GetGripPoint(**It,FCString::Strcmp(Side,TEXT("Right"))==0);
            const double Reach=(FVector::Distance(Shoulder,Elbow)+FVector::Distance(Elbow,Wrist))*.97;
            const double Vertical=FMath::Sqrt(FMath::Max(0.,Reach*Reach-FVector::DistSquared2D(Target,Shoulder)));
            TopLocation.Z=FMath::Min(TopLocation.Z,Shoulder.Z+Vertical+(GetBarCenter().Z-Target.Z));
        }
        TopLocation.Z=FMath::Max(TopLocation.Z,BottomLocation.Z);break;
    }
    const FVector Press = FMath::Lerp(BottomLocation, TopLocation,
        FMath::SmoothStep(0.f, 1.f, VisibleProgress));
    const FVector RestLocation = Rest->GetComponentLocation();
    const float Lift = FMath::SmoothStep(0.f, .22f, Unrack);
    const float Advance = FMath::SmoothStep(.22f, .52f, Unrack);
    const float Lower = FMath::SmoothStep(.52f, 1.f, Unrack);
    // Lift out of the hooks first, then move toward the chest before lowering.
    const FVector AboveHooks = RestLocation + FVector(0, 0, RackClearance) * Lift;
    const FVector ClearOfRack = FMath::Lerp(AboveHooks, FVector(Press.X, Press.Y, AboveHooks.Z), Advance);
    const FVector Position = FMath::Lerp(ClearOfRack, Press, Lower);
    Barbell->SetWorldLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
    ShaftCollision->SetWorldLocation(Position);
    // One natural breath per effort cycle, rather than one voice for every key tap.
    if(GetProgress()<=.02f)bEffortBreathPlayed=false;
    if(HasAuthority()&&IsOccupied()&&GetProgress()>.04f&&GetProgress()>PreviousProgress+.0001f
        &&!bEffortBreathPlayed&&GetWorld()->GetTimeSeconds()-LastBreathTime>1.3f)
    {
        for(TActorIterator<AGlistCharacter> It(GetWorld());It;++It)if(It->GetPullUpBar()==this)
        {
            int32 Variant=FMath::RandRange(1,3);
            if(Variant==LastEffortVariant)Variant=Variant%3+1;
            LastEffortVariant=Variant;
            MulticastBenchSound(FName(*FString::Printf(TEXT("%sEffort%d"),It->CharacterVariant==1?TEXT("Female"):TEXT("Male"),Variant)),.16f);
            LastBreathTime=GetWorld()->GetTimeSeconds();bEffortBreathPlayed=true;break;
        }
    }
    PreviousProgress=GetProgress();
    if(!IsOccupied()&&Unrack<=0.f&&!bRackSoundPlayed)
    {
        if(HasAuthority())MulticastBenchSound(TEXT("LandMetal2"),.22f);
        bRackSoundPlayed=true;
    }
    if (!IsOccupied())
        SetActorTickEnabled(Unrack > 0.f);
}
