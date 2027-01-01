#include "GlistLiftGate.h"
#include "GlistActionAudio.h"
#include "Components/PrimitiveComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
AGlistLiftGate::AGlistLiftGate()
{
    PrimaryActorTick.bCanEverTick=true;bReplicates=true;bAlwaysRelevant=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("GateRoot")));
}
void AGlistLiftGate::BeginPlay()
{
    Super::BeginPlay();
    for(AActor* Leaf:Leaves)
    {
        Closed.Add(Leaf?Leaf->GetActorLocation():FVector::ZeroVector);
        if(Leaf){TInlineComponentArray<UPrimitiveComponent*> Parts(Leaf);for(auto* Part:Parts)Part->SetMobility(EComponentMobility::Movable);}
    }
    Apply();
}
double AGlistLiftGate::Clock() const
{
    const auto* S=GetWorld()->GetGameState();return S?S->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}
float AGlistLiftGate::GetProgress() const
{
    float T=FMath::Clamp(float((Clock()-Motion.StartTime)/FMath::Max(.2f,Duration*FMath::Abs(Motion.To-Motion.From))),0.f,1.f);
    return FMath::Lerp(Motion.From,Motion.To,T*T*(3.f-2.f*T));
}
bool AGlistLiftGate::Occupied() const
{
    for(int32 I=0;I<Leaves.Num();++I)if(Leaves[I]&&Closed.IsValidIndex(I))
    {
        FBox Box=Leaves[I]->GetComponentsBoundingBox(false).ShiftBy(Closed[I]-Leaves[I]->GetActorLocation()).ExpandBy(FVector(4,4,0));
        for(TActorIterator<ACharacter> It(GetWorld());It;++It)
            if(It->GetCapsuleComponent()->IsCollisionEnabled()&&Box.Intersect(It->GetCapsuleComponent()->Bounds.GetBox()))return true;
    }
    return false;
}
bool AGlistLiftGate::SetOpenForGuard(ACharacter* Guard,bool bOpen)
{
    if(!HasAuthority()||!IsValid(Guard)||!Guard->ActorHasTag(TEXT("NPC.Guard.Office"))||Guard->GetWorld()!=GetWorld())return false;
    if(FVector::Dist2D(Guard->GetActorLocation(),GetActorLocation())>240.f)return false;
    return SetOpen(bOpen);
}
bool AGlistLiftGate::SetOpen(bool bOpen)
{
    if(!HasAuthority())return false;
    if(Motion.bOpen==bOpen&&FMath::IsNearlyEqual(Motion.To,bOpen?1.f:0.f))return true;
    if(!bOpen&&Occupied())return false;
    Motion.From=GetProgress();Motion.To=bOpen?1.f:0.f;Motion.StartTime=Clock();Motion.bOpen=bOpen;
    ForceNetUpdate();MulticastSound();UE_LOG(LogTemp,Display,TEXT("GLIST_GUARD_LIFT open=%d"),bOpen);return true;
}
void AGlistLiftGate::Apply()
{
    const float P=GetProgress();
    for(int32 I=0;I<Leaves.Num();++I)if(Leaves[I]&&Closed.IsValidIndex(I))Leaves[I]->SetActorLocation(Closed[I]+Travel*P,false,nullptr,ETeleportType::TeleportPhysics);
}
void AGlistLiftGate::Tick(float Dt)
{
    Super::Tick(Dt);
    if(HasAuthority()&&!Motion.bOpen&&Motion.To<Motion.From&&Occupied())
    {
        Motion.From=GetProgress();Motion.To=1;Motion.StartTime=Clock();Motion.bOpen=true;ForceNetUpdate();MulticastSound();
    }
    Apply();
}
void AGlistLiftGate::OnRep_Motion(){Apply();}
void AGlistLiftGate::MulticastSound_Implementation(){GlistAudio::Play(GetWorld(),TEXT("MetalGrille"),GetActorLocation()+FVector(0,0,130),.25f,1.0f);}
void AGlistLiftGate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(AGlistLiftGate,Motion);}
