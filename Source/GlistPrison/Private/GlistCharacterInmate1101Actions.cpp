#include "GlistCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
constexpr float DoubleClickWindow = .24f;
const FName StrikeSlot(TEXT("DefaultSlot"));
}

bool AGlistCharacter::IsInmate1101StrikePlaying() const
{
    const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    return CharacterVariant == 2 && Anim && Inmate1101StrikeMontage
        && Anim->Montage_IsActive(Inmate1101StrikeMontage);
}

bool AGlistCharacter::CanPlayInmate1101Strike() const
{
    if (CharacterVariant != 2 || Inmate1101SingleStrike.IsNull() || Inmate1101DoubleStrike.IsNull()
        || PullUpBar || IsSleeping() || IsSeated() || IsGateKeypadOpen() || IsPauseMenuOpen() || bIsCrouched
        || !GetCharacterMovement()->IsMovingOnGround() || IsInmate1101StrikePlaying())
        return false;

    const APlayerController* PC = Cast<APlayerController>(Controller);
    return !IsLocallyControlled() || (PC && PC->GetViewTarget() == this && !PC->IsMoveInputIgnored());
}

void AGlistCharacter::Inmate1101StrikePressed()
{
    if (!IsLocallyControlled() || !CanPlayInmate1101Strike()) return;

    FTimerManager& Timers = GetWorldTimerManager();
    if (Timers.IsTimerActive(Inmate1101StrikeClickTimer))
    {
        Timers.ClearTimer(Inmate1101StrikeClickTimer);
        ServerPlayInmate1101Strike(true);
        return;
    }

    Timers.SetTimer(Inmate1101StrikeClickTimer, this,
        &AGlistCharacter::FlushInmate1101SingleStrike, DoubleClickWindow, false);
}

void AGlistCharacter::FlushInmate1101SingleStrike()
{
    if (IsLocallyControlled() && CanPlayInmate1101Strike())
        ServerPlayInmate1101Strike(false);
}

void AGlistCharacter::ServerPlayInmate1101Strike_Implementation(bool bDouble)
{
    if (CanPlayInmate1101Strike()) MulticastPlayInmate1101Strike(bDouble);
}

void AGlistCharacter::MulticastPlayInmate1101Strike_Implementation(bool bDouble)
{
    if (CharacterVariant != 2) return;

    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    UAnimSequence* Clip = (bDouble ? Inmate1101DoubleStrike : Inmate1101SingleStrike).LoadSynchronous();
    if (Anim && Clip)
        Inmate1101StrikeMontage = Anim->PlaySlotAnimationAsDynamicMontage(Clip, StrikeSlot, .08f, .16f);
}
