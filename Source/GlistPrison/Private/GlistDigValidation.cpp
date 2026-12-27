#include "GlistDigSite.h"

#if !UE_BUILD_SHIPPING
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GlistCharacter.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "VoxelTools/VoxelDataTools.h"
#include "VoxelWorld.h"

namespace
{
void TestVoxelExcavation(AGlistDigSite& Site, AGlistCharacter& Player, bool bConcretePassed)
{
    auto* Ground = Cast<AVoxelWorld>(Site.GetVoxelGroundActor());
    UWorld* World = Site.GetWorld();
    const FVector Origin = Site.GetActorLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistVoxelValidation), true, &Player);
    FHitResult Soil;
    const bool bRealHit = World->LineTraceSingleByChannel(Soil, Origin + FVector(0,0,45), Origin - FVector(0,0,90),
        ECC_Visibility, Query) && Site.IsVoxelGround(Soil.GetActor());
    const bool bFirstShovelful = bRealHit && Site.ApplyTool(EGlistDigTool::Shovel, 1, Soil);
    if (!Ground || !bFirstShovelful)
    {
        UE_LOG(LogTemp, Error, TEXT("GLIST_VOXEL_TEST RESULT=0 concrete=%d first=%d ground=%s hit=%s component=%s"),
            bConcretePassed, bFirstShovelful, *GetNameSafe(Ground), *GetNameSafe(Soil.GetActor()), *GetNameSafe(Soil.GetComponent()));
        return;
    }

    const auto Cut = [&](const FVector& Local)
    {
        const FVector Point = Site.GetActorTransform().TransformPosition(Local);
        Site.ApplyTool(EGlistDigTool::Shovel, 2, FHitResult(Ground, nullptr, Point, FVector::UpVector));
    };
    for (double Z = -34.; Z >= -324.; Z -= 18.)
        for (double X : {-23., 0., 23.})
            for (double Y : {-23., 0., 23.})
                Cut(FVector(X,Y,Z));

    for (double Y = 0.; Y <= 202.; Y += 18.)
        for (double Z = -115.; Z >= -325.; Z -= 22.)
            for (double X : {-24., 0., 24.})
                Cut(FVector(X,Y,Z));

    float Shaft = 0.f;
    float Gallery = 0.f;
    UVoxelDataTools::GetValue(Shaft, Ground, FIntVector(0,0,-13));
    UVoxelDataTools::GetValue(Gallery, Ground, FIntVector(0,14,-27));
    FTimerHandle CollisionTimer;
    World->GetTimerManager().SetTimer(CollisionTimer,
        FTimerDelegate::CreateWeakLambda(&Site, [&Site, WeakPlayer = TWeakObjectPtr<AGlistCharacter>(&Player), bConcretePassed, Shaft, Gallery]
        {
            if (!WeakPlayer.IsValid()) return;
            const FVector Origin = Site.GetActorLocation();
            const auto* Capsule = WeakPlayer->GetCapsuleComponent();
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistVoxelCapsule), true, WeakPlayer.Get());
            const FQuat Rotation = FQuat::Identity;
            FHitResult VerticalHit, LateralHit;
            const FVector Lower = Origin - FVector(0,0,218);
            const bool bDown = !Site.GetWorld()->SweepSingleByProfile(VerticalHit, Origin + FVector(0,0,96), Lower,
                Rotation, Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Query);
            const bool bSide = !Site.GetWorld()->SweepSingleByProfile(LateralHit, Lower, Lower + Site.GetActorRightVector() * 155.,
                Rotation, Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Query);
            const bool bGood = bConcretePassed && Shaft > 0.f && Gallery > 0.f && bDown && bSide;
            UE_LOG(LogTemp, Display, TEXT("GLIST_VOXEL_TEST RESULT=%d concrete=%d edits=%d shaft=%.5f gallery=%.5f down=%d side=%d blockers=%s,%s lateralImpact=%s"),
                bGood, bConcretePassed, Site.State.Soil, Shaft, Gallery, bDown, bSide,
                *GetNameSafe(VerticalHit.GetComponent()), *GetNameSafe(LateralHit.GetComponent()),
                *Site.GetActorTransform().InverseTransformPosition(LateralHit.ImpactPoint).ToCompactString());
        }), 2.5f, false);
}
}

void RunGlistDigValidation(AGlistDigSite& Site)
{
    UWorld* World = Site.GetWorld();
    auto* Player = Cast<AGlistCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
    if (!Player)
    {
        UE_LOG(LogTemp, Error, TEXT("GLIST_DIG_TEST no pawn"));
        return;
    }
    const FVector Origin = Site.GetActorLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDigValidation), true, Player);
    const FVector PreviousPosition = Player->GetActorLocation();
    const auto Slide = [&](AGlistDigSite& Room)
    {
        const double Inward = FMath::Sign(Room.ToiletOffset.X);
        for (const FVector& Offset : {FVector(Inward*34, 196, 91), FVector(Inward*45, 176, 91),
             FVector(Inward*85, 172, 91), FVector(Inward*93, 132, 91), FVector(Inward*70, 165, 91)})
        {
            Player->SetActorLocation(Room.GetActorLocation() + Offset);
            const FRotator View = (Room.GetToiletLocation() - Player->GetPawnViewLocation()).Rotation();
            if (Room.TryMoveToilet(*Player, View))
            {
                Room.Tick(1.f);
                return true;
            }
        }
        return false;
    };
    bool bHammerPickup = false;
    bool bShovelPickup = false;
    const bool bMouseTest = FParse::Param(FCommandLine::Get(), TEXT("GlistDigMouseTest"));
    for (TActorIterator<AGlistDigTool> It(World); It; ++It)
    {
        if (bMouseTest && It->Kind != EGlistDigTool::Hammer) continue;
        for (const FVector& Offset : {FVector(90,0,90), FVector(-90,0,90), FVector(0,90,90), FVector(0,-90,90)})
        {
            Player->SetActorLocation(FVector(It->GetActorLocation().X, It->GetActorLocation().Y, 0.) + Offset);
            const FRotator View = (It->GetActorLocation() - Player->GetPawnViewLocation()).Rotation();
            if (It->TryPickUp(*Player, View) && Player->GetDigTool() == *It)
            {
                if (It->Kind == EGlistDigTool::Hammer) bHammerPickup = true;
                else bShovelPickup = true;
                if (!bMouseTest || It->Kind != EGlistDigTool::Hammer) It->Drop();
                break;
            }
        }
    }
    bool bToiletsPass = true;
    const auto* Capsule = Player->GetCapsuleComponent();
    for (TActorIterator<AGlistDigSite> It(World); It; ++It)
    {
        AGlistDigSite& Room = **It;
        const bool bOpened = Slide(Room);
        const double FreeSide = -FMath::Sign(Room.ToiletOffset.X);
        const FVector Center = Room.GetActorLocation() + FVector(12 * FreeSide, 0, Capsule->GetScaledCapsuleHalfHeight() + 3.);
        FHitResult Blocker;
        const bool bAisle = bOpened && !World->SweepSingleByProfile(Blocker, Center + FVector(0,95,0), Center,
            FQuat::Identity, Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Query);
        const bool bClosed = bOpened && Slide(Room);
        bToiletsPass &= bAisle && bClosed;
        UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST toilet=%s moved=%d reset=%d aisle=%d blocker=%s"),
            *Room.GetActorNameOrLabel(), bOpened, bClosed, bAisle, *GetNameSafe(Blocker.GetActor()));
        if (&Room == &Site && bClosed) bToiletsPass &= Slide(Room);
    }
    if (bMouseTest)
    {
        auto* PC = Cast<APlayerController>(Player->GetController());
        if (!PC || !Player->GetDigTool() || Player->GetDigTool()->Kind != EGlistDigTool::Hammer)
        {
            UE_LOG(LogTemp, Error, TEXT("GLIST_DIG_TEST MOUSE=0 no hammer or controller"));
            return;
        }
        const double X = -12. * FMath::Sign(Site.ToiletOffset.X);
        const FVector Target = Origin + FVector(X,12,0);
        Player->SetActorLocation(Origin + FVector(X,80,92));
        PC->SetControlRotation((Target - Player->GetPawnViewLocation()).Rotation());
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.f));
        FTimerHandle MouseTimer;
        World->GetTimerManager().SetTimer(MouseTimer, FTimerDelegate::CreateWeakLambda(&Site, [&Site, WeakPC = TWeakObjectPtr<APlayerController>(PC)]
        {
            if (WeakPC.IsValid()) WeakPC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0.f));
            const bool bHit = Site.State.Cracked != 0;
            UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST MOUSE=%d cracked=%d"), bHit, Site.State.Cracked);
        }), .2f, false);
        return;
    }
    const auto Trace = [&](FHitResult& Hit, FVector At, double From = 45.)
    {
        return World->LineTraceSingleByChannel(Hit, At + FVector(0,0,From), At - FVector(0,0,390), ECC_Visibility, Query);
    };
    TArray<UStaticMeshComponent*> Pieces;
    Site.GetComponents(Pieces);
    bool bTilesPass = true;
    for (UStaticMeshComponent* Piece : Pieces)
    {
        if (!Piece->GetName().StartsWith(TEXT("ConcreteTile"))) continue;
        FHitResult Hit;
        bTilesPass &= Trace(Hit, Piece->GetComponentLocation()) && Hit.GetComponent() == Piece;
        bTilesPass &= !Site.ApplyTool(EGlistDigTool::Shovel, 1, Hit);
        bTilesPass &= Site.ApplyTool(EGlistDigTool::Hammer, 1, Hit);
        bTilesPass &= Site.ApplyTool(EGlistDigTool::Hammer, 1, Hit);
    }
    if (Site.bUseVoxelGround)
    {
        TestVoxelExcavation(Site, *Player, bTilesPass && bToiletsPass && bHammerPickup && bShovelPickup);
        return;
    }
    bool bSoilPass = true;
    for (int32 Step = 0; Step < Site.RequiredSoil; ++Step)
    {
        FHitResult Hit;
        const bool bSoilHit = Trace(Hit, Origin) && Hit.GetActor() == &Site && GetNameSafe(Hit.GetComponent()) == TEXT("Soil");
        if (!bSoilHit && bSoilPass)
            UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST soil miss step=%d actor=%s component=%s z=%.1f"),
                Step, *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), Hit.ImpactPoint.Z);
        bSoilPass &= bSoilHit;
        bSoilPass &= !Site.ApplyTool(EGlistDigTool::Hammer, 1, Hit);
        bSoilPass &= Site.ApplyTool(EGlistDigTool::Shovel, 1, Hit);
    }
    FHitResult FinalHit;
    Trace(FinalHit, Origin, 15.);
    FHitResult CapsuleHit;
    const bool bCapsuleBlocked = World->SweepSingleByProfile(CapsuleHit, Origin + FVector(0,0,100),
        Origin - FVector(0,0,230), FQuat::Identity, Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Query);
    // Test lateral clearance above the support surface, without touching the floor in the sweep.
    const FVector Below = Origin - FVector(0,0,218);
    FHitResult GalleryHit;
    const bool bGalleryBlocked = World->SweepSingleByProfile(GalleryHit, Below,
        Below + Site.GetActorRightVector() * 200., FQuat::Identity, Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Query);
    const bool bOpen = Site.IsTunnelOpen() && FinalHit.ImpactPoint.Z < Origin.Z - 300. && !bCapsuleBlocked && !bGalleryBlocked;
    UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST gallery=%d blocker=%s component=%s hit=%s"),
        !bGalleryBlocked, *GetNameSafe(GalleryHit.GetActor()), *GetNameSafe(GalleryHit.GetComponent()), *GalleryHit.ImpactPoint.ToString());
    Player->SetActorLocation(Origin - FVector(0,0,240));
    const bool bClimbed = Site.TryMoveToilet(*Player, FRotator::ZeroRotator) && Player->GetActorLocation().Z > 0.;
    FHitResult Cover;
    const bool bConcealed = Slide(Site) && !Site.State.bToiletMoved && Site.IsTunnelOpen()
        && Trace(Cover, Origin, 12.) && GetNameSafe(Cover.GetComponent()) == TEXT("IntactFloor");
    const bool bReopened = Slide(Site) && Site.State.bToiletMoved && Site.IsTunnelOpen();
    const bool bTools = bHammerPickup && bShovelPickup;
    for (double X : {-50., 70., 2030., 2190.})
    {
        FHitResult Yard;
        if (Trace(Yard, FVector(X, Origin.Y, Origin.Z), 40.))
            UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST yard x=%.0f y=%.0f z=%.1f actor=%s"),
                X, Origin.Y, Yard.ImpactPoint.Z, *GetNameSafe(Yard.GetActor()));
    }
    UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST RESULT=%d toilets=%d concrete=%d soil=%d tunnel=%d tools=%d climb=%d conceal=%d reopen=%d floor=%s z=%.1f capsule=%s"),
        bToiletsPass && bTilesPass && bSoilPass && bOpen && bTools && bClimbed && bConcealed && bReopened,
        bToiletsPass, bTilesPass, bSoilPass, bOpen, bTools, bClimbed, bConcealed, bReopened,
        *GetNameSafe(FinalHit.GetActor()), FinalHit.ImpactPoint.Z, *GetNameSafe(CapsuleHit.GetActor()));
    Player->SetActorLocation(PreviousPosition, false, nullptr, ETeleportType::TeleportPhysics);
}
#endif
