#include "GlistCharacter.h"

#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GlistDigImpactShake.h"
#include "GlistDigSite.h"
#include "GlistGameplaySettings.h"

AActor* AGlistCharacter::FindDigInteraction() const
{
    const FRotator View = Controller ? Controller->GetControlRotation() : GetActorRotation();
    AActor* Best = nullptr;
    double Distance = TNumericLimits<double>::Max();
    for (TActorIterator<AGlistDigTool> It(GetWorld()); It; ++It)
    {
        const double Candidate = FVector::DistSquared(GetPawnViewLocation(), It->GetActorLocation());
        if (Candidate < Distance && It->CanPickUp(*this, View)) { Best = *It; Distance = Candidate; }
    }
    for (TActorIterator<AGlistDigSite> It(GetWorld()); It; ++It)
    {
        const double Candidate = FVector::DistSquared(GetPawnViewLocation(), It->GetToiletLocation());
        if (Candidate < Distance && It->CanMoveToilet(*this, View)) { Best = *It; Distance = Candidate; }
    }
    return Best;
}

const AGlistDigSite* AGlistCharacter::FindDigWork(FVector& ImpactPoint) const
{
    const FRotator View = Controller ? Controller->GetControlRotation() : GetActorRotation();
    const FVector Eye = GetPawnViewLocation();
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDigHint), true, this);
    const float Range = IsValid(DigTool) ? DigTool->WorkRange : 305.f;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * Range, ECC_Visibility, Query))
        return nullptr;
    const AActor* HitActor = Hit.GetActor();
    const auto* Site = Cast<AGlistDigSite>(HitActor);
    if (!Site && IsValid(HitActor)) Site = Cast<AGlistDigSite>(HitActor->GetOwner());
    if (!Site || !Site->State.bToiletMoved || (!Site->bUseVoxelGround && Site->IsTunnelOpen()) ||
        Hit.ImpactPoint.Z > Site->GetActorLocation().Z + 1.) return nullptr;
    ImpactPoint = Hit.ImpactPoint;
    return Site;
}

void AGlistCharacter::SetDigTool(AGlistDigTool* Tool)
{
    if (!HasAuthority()) return;
    DigTool = Tool;
    ForceNetUpdate();
}

void AGlistCharacter::NotifyDigGesture(const FVector& Point)
{
    if (HasAuthority()) MulticastInteractionGesture(Point);
}

void AGlistCharacter::UseDigTool()
{
    if (DigTool && Controller && !IsGateKeypadOpen() && !IsPauseMenuOpen() && !IsSleeping() && !GetPullUpBar())
        ServerUseDigTool(Controller->GetControlRotation());
}

void AGlistCharacter::ServerUseDigTool_Implementation(FRotator View)
{
    if (IsValid(DigTool) && Controller && !IsSleeping() && !GetPullUpBar() && DigTool->TryUse(*this, View))
        ClientDigImpact(DigTool->Kind == EGlistDigTool::Hammer);
}

void AGlistCharacter::ClientDigImpact_Implementation(bool bHammer)
{
    if (!UGlistGameplaySettings::Get()->bCameraShake) return;
    auto* PC = Cast<APlayerController>(Controller);
    if (PC && PC->PlayerCameraManager)
        PC->PlayerCameraManager->StartCameraShake(UGlistDigImpactShake::StaticClass(), bHammer ? 1.f : .42f);
}

void AGlistCharacter::DropDigTool()
{
    if (DigTool && !IsGateKeypadOpen() && !IsPauseMenuOpen())
        ServerDropDigTool();
}

void AGlistCharacter::ServerDropDigTool_Implementation()
{
    if (IsValid(DigTool)) DigTool->Drop();
}
