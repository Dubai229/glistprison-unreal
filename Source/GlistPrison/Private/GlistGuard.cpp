#include "GlistGuard.h"
#include "GlistCellDoorControl.h"
#include "GlistRoomDoor.h"
#include "GlistLiftGate.h"
#include "GlistActionAudio.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AGlistGuard::AGlistGuard()
{
    PrimaryActorTick.bCanEverTick=true;bReplicates=true;SetReplicateMovement(true);
    SetNetUpdateFrequency(30.f);Tags.Add(TEXT("NPC.Guard.Office"));
    GetCapsuleComponent()->InitCapsuleSize(34,95);
    GetMesh()->SetRelativeLocation(FVector(0,0,-96.85));GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    GetMesh()->SetCollisionProfileName(TEXT("NoCollision"));
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    BaseEyeHeight=67;bUseControllerRotationYaw=false;
    auto* Move=GetCharacterMovement();Move->bRunPhysicsWithNoController=true;Move->bOrientRotationToMovement=true;
    Move->RotationRate=FRotator(0,160,0);Move->MaxAcceleration=300;Move->BrakingDecelerationWalking=600;
    Move->MaxStepHeight=30;Move->MaxWalkSpeed=WalkSpeed;Move->bCanWalkOffLedges=false;
    for(int32 I=1;I<=4;++I)
    {
        const FString Path=FString::Printf(TEXT("/Game/Prison/Audio/Footsteps/S_Footstep_SoftWalk_%02d"),I);
        ConstructorHelpers::FObjectFinder<USoundBase> Sound(*Path);if(Sound.Succeeded())Footsteps.Add(Sound.Object);
    }
    Attenuation=CreateDefaultSubobject<USoundAttenuation>(TEXT("BootAttenuation"));
    Attenuation->Attenuation.bAttenuate=true;Attenuation->Attenuation.bSpatialize=true;
    Attenuation->Attenuation.AttenuationShapeExtents=FVector(100);Attenuation->Attenuation.FalloffDistance=800;
    Attenuation->Attenuation.bEnableOcclusion=true;Attenuation->Attenuation.OcclusionVolumeAttenuation=.25f;
}
void AGlistGuard::BeginPlay()
{
    Super::BeginPlay();GetCharacterMovement()->MaxWalkSpeed=WalkSpeed;
    if(HasAuthority())Health=FMath::Max(1.f,MaxHealth);
    LastStepPosition=GetActorLocation();
    UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_READY health=%.0f stops=%d location=%s"),Health,Patrol.Num(),*GetActorLocation().ToString());
}
void AGlistGuard::SetPhase(EPhase Next)
{
    Phase=Next;PhaseTime=0;RetryTime=0;
    const bool Tap=Next==EPhase::Tap;
    if(Tap!=bTapping){bTapping=Tap;TapElapsed=0;ForceNetUpdate();}
    if(Next!=EPhase::Walk)GetCharacterMovement()->StopMovementImmediately();
}
void AGlistGuard::AdvanceStop()
{
    ++StopIndex;Waypoint=0;LastDistance=BIG_NUMBER;NoProgressTime=0;
    if(StopIndex>=Patrol.Num())
    {
        bCompletedFirstRound=true;
        UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_ROUND_COMPLETE steps=%d health=%.0f"),FootstepsPlayed,Health);
        if(FParse::Param(FCommandLine::Get(),TEXT("GlistGuardPatrolTest")))
        {
            const bool Pass=FootstepsPlayed>10&&FMath::IsNearlyEqual(Health,MaxHealth);
            UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_TEST result=%s"),Pass?TEXT("PASS"):TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);return;
        }
        StopIndex=FMath::Clamp(RepeatFrom,0,FMath::Max(0,Patrol.Num()-1));
    }
    if(Patrol.IsValidIndex(StopIndex))UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_STOP index=%d label=%s"),StopIndex,*Patrol[StopIndex].Label);
    SetPhase(EPhase::Walk);ForceNetUpdate();
}
bool AGlistGuard::OperateTarget()
{
    const auto& Stop=Patrol[StopIndex];
    if(auto* Cells=Cast<AGlistCellDoorControl>(Stop.Target))return Cells->OpenForGuard(this);
    if(auto* Door=Cast<AGlistRoomDoor>(Stop.Target))return Door->OpenForGuard(this);
    if(auto* Gate=Cast<AGlistLiftGate>(Stop.Target))return Gate->SetOpenForGuard(this,true);
    return Stop.Action==EGuardAction::Inspect;
}
bool AGlistGuard::TargetReady() const
{
    const auto& Stop=Patrol[StopIndex];
    if(const auto* Cells=Cast<AGlistCellDoorControl>(Stop.Target))return Cells->GetPhase()==ECellDoorPhase::Open;
    if(const auto* Door=Cast<AGlistRoomDoor>(Stop.Target))return Door->IsOpen()&&!Door->IsMoving()&&FMath::Abs(Door->GetAngle())>=Door->SwingDegrees*.85f;
    if(const auto* Gate=Cast<AGlistLiftGate>(Stop.Target))return Gate->IsOpen();
    return true;
}
void AGlistGuard::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!HasAuthority()||Health<=0||Patrol.IsEmpty())return;
    PhaseTime+=Dt;
    if(Phase==EPhase::Start){if(PhaseTime>=InitialDelay)SetPhase(EPhase::Walk);return;}
    if(!Patrol.IsValidIndex(StopIndex))return;
    auto& Stop=Patrol[StopIndex];
    if(Phase==EPhase::Walk)
    {
        if(!Stop.Path.IsValidIndex(Waypoint)){SetPhase(EPhase::Turn);return;}
        FVector Delta=Stop.Path[Waypoint]-GetActorLocation();Delta.Z=0;
        const float Distance=Delta.Size();
        if(Distance<12.f){++Waypoint;LastDistance=BIG_NUMBER;NoProgressTime=0;return;}
        if(Distance<LastDistance-2.f){LastDistance=Distance;NoProgressTime=0;}else NoProgressTime+=Dt;
        AddMovementInput(Delta/Distance,FMath::Clamp(Distance/45.f,.25f,1.f),true);
        if(NoProgressTime>4.f)
        {
            // Yield to a player blocking a narrow passage; collision stays active.
            GetCharacterMovement()->StopMovementImmediately();
            if(NoProgressTime>12.f){UE_LOG(LogTemp,Warning,TEXT("GLIST_GUARD_BLOCKED stop=%d waypoint=%d at=%s target=%s"),StopIndex,Waypoint,*GetActorLocation().ToString(),*Stop.Path[Waypoint].ToString());NoProgressTime=4.f;}
        }
        UpdateFootsteps(Dt);
    }
    else if(Phase==EPhase::Turn)
    {
        const FVector Focus=Stop.LookAt;
        const float TargetYaw=(Focus-GetActorLocation()).Rotation().Yaw;
        FRotator Rotation=GetActorRotation();Rotation.Yaw=FMath::FixedTurn(Rotation.Yaw,TargetYaw,100.f*Dt);SetActorRotation(Rotation);
        if(FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw,TargetYaw))<3.f)SetPhase(EPhase::Before);
    }
    else if(Phase==EPhase::Before&&PhaseTime>=Stop.WaitBefore)
    {
        if(Stop.Action==EGuardAction::Inspect||(Stop.Action==EGuardAction::Door&&TargetReady()))SetPhase(EPhase::After);
        else{bInteractionDone=false;bInteractionAccepted=false;SetPhase(EPhase::Tap);}
    }
    else if(Phase==EPhase::Tap)
    {
        TapElapsed=PhaseTime;
        const float Length=TapAnimation?TapAnimation->GetPlayLength():2.f;
        if(!bInteractionDone&&PhaseTime>=Length*.5f)
        {
            bInteractionDone=true;bInteractionAccepted=OperateTarget();
            if(bInteractionAccepted)GlistAudio::Play(GetWorld(),TEXT("UISelect"),Stop.LookAt,.08f,1.f);
            UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_TAP stop=%d accepted=%d waited=%.1f target=%s"),StopIndex,bInteractionAccepted,Stop.WaitBefore,*GetNameSafe(Stop.Target));
        }
        if(PhaseTime>=Length+.15f)SetPhase(EPhase::After);
    }
    else if(Phase==EPhase::After)
    {
        if(Stop.Action!=EGuardAction::Inspect&&!TargetReady())
        {
            RetryTime+=Dt;if(RetryTime>1.f){RetryTime=0;bInteractionAccepted=OperateTarget();}
            if(!bInteractionAccepted&&PhaseTime>3.f){bInteractionDone=false;SetPhase(EPhase::Tap);}return;
        }
        if(PhaseTime>=Stop.WaitAfter)AdvanceStop();
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("GlistGuardPatrolTest"))&&GetWorld()->GetTimeSeconds()>600.f)
    {
        UE_LOG(LogTemp,Error,TEXT("GLIST_GUARD_TEST timeout stop=%d phase=%d"),StopIndex,int32(Phase));FPlatformMisc::RequestExitWithStatus(false,1);
    }
}
void AGlistGuard::UpdateFootsteps(float Dt)
{
    const FVector Position=GetActorLocation();
    const float Distance=FVector::Dist2D(Position,LastStepPosition);LastStepPosition=Position;
    if(Distance>50||GetVelocity().Size2D()<15||!GetCharacterMovement()->IsMovingOnGround()){StepDistance=0;return;}
    StepDistance+=Distance;
    if(StepDistance>=60.f&&!Footsteps.IsEmpty())
    {
        StepDistance=FMath::Fmod(StepDistance,60.f);LastStep=(LastStep+FMath::RandRange(1,FMath::Max(1,Footsteps.Num()-1)))%Footsteps.Num();
        MulticastFootstep(uint8(LastStep),Position-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));++FootstepsPlayed;
    }
}
void AGlistGuard::MulticastFootstep_Implementation(uint8 Index,FVector Position)
{
    if(GetNetMode()!=NM_DedicatedServer&&Footsteps.IsValidIndex(Index))UGameplayStatics::PlaySoundAtLocation(this,Footsteps[Index],Position,.24f,FMath::FRandRange(.86f,.94f),0,Attenuation);
}
bool AGlistGuard::ShouldTakeDamage(float Damage,const FDamageEvent&,AController*,AActor*) const
{
    // This scripted NPC deliberately has no player controller. Its health still
    // uses ordinary authoritative damage events and the actor's damageable flag.
    return HasAuthority()&&CanBeDamaged()&&Health>0&&FMath::IsFinite(Damage)&&Damage>0;
}
float AGlistGuard::TakeDamage(float Damage,const FDamageEvent& Event,AController* EventInstigator,AActor* Causer)
{
    if(!HasAuthority()||Health<=0||!FMath::IsFinite(Damage)||Damage<=0)return 0;
    const float Applied=FMath::Min(Health,Super::TakeDamage(Damage,Event,EventInstigator,Causer));
    Health=FMath::Clamp(Health-FMath::Max(0.f,Applied),0.f,MaxHealth);OnRep_Health();ForceNetUpdate();return Applied;
}
void AGlistGuard::OnRep_Health(){if(Health<=0){SetPhase(EPhase::Dead);GetCharacterMovement()->DisableMovement();}}
float AGlistGuard::GetInteractionReach() const
{
    if(!bTapping||Health<=0)return 0.f;
    const float T=TapElapsed/FMath::Max(.1f,TapAnimation?TapAnimation->GetPlayLength():2.f);
    return FMath::SmoothStep(.12f,.42f,T)*(1.f-FMath::SmoothStep(.65f,.95f,T));
}
FVector AGlistGuard::GetInteractionTarget() const
{
    return Patrol.IsValidIndex(StopIndex)?Patrol[StopIndex].LookAt:GetActorLocation();
}
void AGlistGuard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AGlistGuard,Health);DOREPLIFETIME(AGlistGuard,StopIndex);DOREPLIFETIME(AGlistGuard,bTapping);DOREPLIFETIME(AGlistGuard,TapElapsed);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/DamageType.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistGuardHealthTest,"Glist.Guard.Health",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistGuardHealthTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto* Guard=World->SpawnActor<AGlistGuard>();
    TestEqual(TEXT("Guard starts with 300 HP"),Guard->Health,300.f);
    FDamageEvent Event(UDamageType::StaticClass());
    Guard->SetCanBeDamaged(false);
    TestEqual(TEXT("Damageable flag is respected"),Guard->TakeDamage(25,Event,nullptr,nullptr),0.f);
    Guard->SetCanBeDamaged(true);
    TestEqual(TEXT("Damage is applied"),Guard->TakeDamage(75,Event,nullptr,nullptr),75.f);
    TestEqual(TEXT("Health decreases to 225"),Guard->Health,225.f);
    TestEqual(TEXT("Healing cannot be supplied as negative damage"),Guard->TakeDamage(-20,Event,nullptr,nullptr),0.f);
    TestEqual(TEXT("Negative damage preserves health"),Guard->Health,225.f);
    TestEqual(TEXT("Lethal damage is capped at remaining health"),Guard->TakeDamage(1000,Event,nullptr,nullptr),225.f);
    TestEqual(TEXT("Health cannot go below zero"),Guard->Health,0.f);
    TestEqual(TEXT("Dead guard cannot receive further damage"),Guard->TakeDamage(5,Event,nullptr,nullptr),0.f);
    World->DestroyWorld(false);return true;
}
#endif
