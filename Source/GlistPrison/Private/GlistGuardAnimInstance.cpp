#include "GlistGuardAnimInstance.h"
#include "GlistGuard.h"
#include "GameFramework/CharacterMovementComponent.h"
void UGlistGuardAnimInstance::NativeUpdateAnimation(float Dt)
{
    UAnimInstance::NativeUpdateAnimation(Dt);
    const auto* Guard=Cast<AGlistGuard>(TryGetPawnOwner());
    if(!Guard)return;
    Speed=Guard->GetVelocity().Size2D();
    bWalking=Speed>5.f;
    bTapping=Guard->IsTapping();TapTime=Guard->GetTapTime();
    PlaybackRate=FMath::Clamp(Speed/FMath::Max(1.f,Guard->WalkSpeed),.65f,1.35f);
    bGround=Guard->GetCharacterMovement()->IsMovingOnGround();
    bEnableFootIK=bGround;GroundContactWeight=1.f;
    bTurnLeft=bTurnRight=bCrouched=false;
}
