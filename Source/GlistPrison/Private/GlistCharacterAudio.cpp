#include "GlistCharacter.h"
#include "GlistActionAudio.h"
#include "GlistLaundryWater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/PrimitiveComponent.h"

void AGlistCharacter::MulticastActionSound_Implementation(FName Name,FVector_NetQuantize Position,float Volume)
{
    // Autonomous movement already plays its predicted jump/contact locally.
    if(GetLocalRole()!=ROLE_AutonomousProxy)GlistAudio::Play(GetWorld(),Name,Position,Volume);
}
void AGlistCharacter::PlayMovementSound(FName Name,const FVector& Position,float Volume)
{
    if(HasAuthority())MulticastActionSound(Name,Position,Volume);
    else if(IsLocallyControlled())GlistAudio::Play(GetWorld(),Name,Position,Volume);
}
void AGlistCharacter::OnJumped_Implementation()
{
    Super::OnJumped_Implementation();

}
void AGlistCharacter::Landed(const FHitResult& Hit)
{
    const float ImpactSpeed=FMath::Max(0.f,-float(GetVelocity().Z));
    Super::Landed(Hit);
    if(ImpactSpeed<160.f||GetPullUpBar()||IsSleeping())return;
    const auto Surface=GlistAudio::SurfaceAt(GetWorld(),Hit);
    PlayMovementSound(GlistAudio::LandingName(Surface),Hit.ImpactPoint,FMath::GetMappedRangeValueClamped(FVector2D(160,700),FVector2D(.16f,.34f),ImpactSpeed));
    if(Surface==GlistAudio::ESurface::Water)
    {
        AGlistLaundryWater::ReactToFootstep(this,true,0);
        AGlistLaundryWater::ReactToFootstep(this,true,1);
    }
}
void AGlistCharacter::NotifyHit(UPrimitiveComponent* MyComp,AActor* Other,UPrimitiveComponent* OtherComp,bool bSelfMoved,FVector HitLocation,FVector HitNormal,FVector NormalImpulse,const FHitResult& Hit)
{
    Super::NotifyHit(MyComp,Other,OtherComp,bSelfMoved,HitLocation,HitNormal,NormalImpulse,Hit);
    HandleMovementImpact(Hit);
}
void AGlistCharacter::HandleMovementImpact(const FHitResult& Hit)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("GlistAudioTest")))UE_LOG(LogTemp,Display,TEXT("GLIST_CONTACT actor=%s part=%s normal=%s falling=%d speed=%.1f metal=%d"),*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactNormal.ToString(),GetCharacterMovement()->IsFalling(),GetVelocity().Size(),GlistAudio::IsMetal(Hit));
    const float Now=GetWorld()->GetTimeSeconds();
    // Movement may already have projected velocity away from the wall by NotifyHit.
    // Use this frame's incoming speed as well, and classify the actual grille mesh.
    if(!GetCharacterMovement()->IsFalling()||GetPullUpBar()||Hit.ImpactNormal.Z>.5f||Now-LastMetalHitTime<.45f||FMath::Max(GetVelocity().Size(),PreImpactVelocity.Size())<45.f||!GlistAudio::IsMetal(Hit))return;
    LastMetalHitTime=Now;
    PlayMovementSound(TEXT("MetalImpact"),Hit.ImpactPoint,.32f);
}
