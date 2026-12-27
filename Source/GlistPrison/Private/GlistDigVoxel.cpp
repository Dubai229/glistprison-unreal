#include "GlistDigSite.h"
#include "GlistDigVoxelGenerator.h"
#include "TimerManager.h"
#include "VoxelComponents/VoxelInvokerComponent.h"
#include "VoxelGenerators/VoxelGeneratorHelpers.h"
#include "VoxelMaterialBuilder.h"
#include "VoxelTools/Gen/VoxelSphereTools.h"
#include "VoxelTools/VoxelBlueprintLibrary.h"
#include "VoxelTools/VoxelDataTools.h"
#include "VoxelRender/IVoxelLODManager.h"
#include "VoxelWorld.h"

namespace
{
constexpr float DigVoxelSize = 9.f;
constexpr int32 MaxExcavationEdits = 2048;

double BoxDensity(const FVector& Point, const FVector& Center, const FVector& Extent)
{
    const FVector Offset = (Point - Center).GetAbs() - Extent;
    return FVector(FMath::Max(0., Offset.X), FMath::Max(0., Offset.Y), FMath::Max(0., Offset.Z)).Size()
        + FMath::Min(0., Offset.GetMax());
}

class FGlistDigVoxelInstance final : public TVoxelGeneratorInstanceHelper<FGlistDigVoxelInstance, UGlistDigVoxelGenerator>
{
public:
    using Super = TVoxelGeneratorInstanceHelper<FGlistDigVoxelInstance, UGlistDigVoxelGenerator>;
    explicit FGlistDigVoxelInstance(UGlistDigVoxelGenerator* Generator) : Super(Generator) {}

    v_flt GetValueImpl(v_flt X, v_flt Y, v_flt Z, int32, const FVoxelItemStack&) const
    {
        const FVector Point = FVector(X, Y, Z) * DigVoxelSize;
        const double Shaft = BoxDensity(Point, FVector(0., 0., -187.), FVector(47., 48., 149.));
        const double Gallery = BoxDensity(Point, FVector(0., 153., -185.), FVector(62., 112., 151.));
        const double Texture = 1.6 * FMath::Sin(X * 1.13 + Z * .71) * FMath::Cos(Y * .88 - Z * .56);
        return (FMath::Min(Shaft, Gallery) + Texture) / DigVoxelSize;
    }

    FVoxelMaterial GetMaterialImpl(v_flt, v_flt, v_flt, int32, const FVoxelItemStack&) const
    {
        FVoxelMaterialBuilder Material;
        Material.SetMaterialConfig(EVoxelMaterialConfig::RGB);
        Material.SetColor(FColor::White);
        return Material.Build();
    }

    TVoxelRange<v_flt> GetValueRangeImpl(const FVoxelIntBox&, int32, const FVoxelItemStack&) const
    {
        return TVoxelRange<v_flt>::Infinite();
    }

    virtual FVector GetUpVector(v_flt, v_flt, v_flt) const override { return FVector::UpVector; }
};
}

TVoxelSharedRef<FVoxelGeneratorInstance> UGlistDigVoxelGenerator::GetInstance()
{
    return MakeVoxelShared<FGlistDigVoxelInstance>(this);
}

void AGlistDigSite::EnsureVoxelGround()
{
    if (!bUseVoxelGround || !State.bActiveSite || IsValid(VoxelGround) || !HasActorBegunPlay()) return;

    const FTransform Placement(GetActorRotation(), GetActorLocation());
    VoxelGround = GetWorld()->SpawnActorDeferred<AVoxelWorld>(AVoxelWorld::StaticClass(), Placement, this, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!VoxelGround) return;

    VoxelGround->SetReplicates(false);
    VoxelGround->VoxelSize = DigVoxelSize;
    VoxelGround->SetRenderOctreeDepth(2);
    VoxelGround->bUseCustomWorldBounds = true;
    VoxelGround->CustomWorldBounds = FVoxelIntBox(FIntVector(-10,-8,-42), FIntVector(10,33,3));
    VoxelGround->MinLOD = VoxelGround->MaxLOD = 0;
    VoxelGround->bEnableNavmesh = false;
    VoxelGround->bMergeAssetActors = false;
    VoxelGround->bMergeDisableEditsBoxes = false;
    VoxelGround->VoxelMaterial = VoxelEarth ? VoxelEarth : Earth;
    VoxelGround->Generator = FVoxelGeneratorPicker(UGlistDigVoxelGenerator::StaticClass());
    VoxelGround->FinishSpawning(Placement);

    auto* Invoker = NewObject<UVoxelSimpleInvokerComponent>(VoxelGround);
    Invoker->SetupAttachment(VoxelGround->GetRootComponent());
    Invoker->SetRelativeLocation(FVector(0,115,-170));
    Invoker->bUseForNavmesh = false;
    Invoker->bUseForEvents = false;
    VoxelGround->AddInstanceComponent(Invoker);
    Invoker->RegisterComponent();
    VoxelGround->OnWorldLoaded.AddDynamic(this, &AGlistDigSite::OnVoxelGroundLoaded);
    VoxelGround->CreateWorld();
    OnRep_ExcavationEdits();
}

void AGlistDigSite::OnVoxelGroundLoaded()
{
    if (IsValid(VoxelGround)) OnRep_State();
}

AActor* AGlistDigSite::GetVoxelGroundActor() const
{
    return VoxelGround.Get();
}

bool AGlistDigSite::IsVoxelGround(const AActor* Actor) const
{
    return IsValid(Actor) && Actor == VoxelGround;
}

bool AGlistDigSite::Excavate(const FHitResult& Hit, int32 Power)
{
    if (!IsVoxelGround(Hit.GetActor()) || !VoxelGround->IsCreated() || ExcavationEdits.Num() >= MaxExcavationEdits) return false;
    FGlistExcavationEdit Edit;
    Edit.Radius = FMath::Clamp(2 + Power, 3, 5);
    const FVector Target = GetActorTransform().InverseTransformPosition(Hit.ImpactPoint - Hit.ImpactNormal * 8.) / DigVoxelSize;
    Edit.Center = FIntVector(FMath::RoundToInt(Target.X), FMath::RoundToInt(Target.Y), FMath::RoundToInt(Target.Z));
    if (FMath::Abs(Edit.Center.X) > 8 || Edit.Center.Y < -6 || Edit.Center.Y > 30 || Edit.Center.Z < -38 || Edit.Center.Z > -3) return false;

    TArray<FModifiedVoxelValue> Changed;
    UVoxelSphereTools::RemoveSphere(VoxelGround, FVector(Edit.Center), Edit.Radius, &Changed, nullptr, false, false);
    if (Changed.IsEmpty()) return false;
    ExcavationEdits.Add(Edit);
    AppliedExcavationEdits = ExcavationEdits.Num();
    State.Soil = ExcavationEdits.Num();
    return true;
}

void AGlistDigSite::OnRep_ExcavationEdits()
{
    if (!IsValid(VoxelGround) || !VoxelGround->IsCreated() || AppliedExcavationEdits >= ExcavationEdits.Num()) return;

    // Replay the complete server history, including on the initial replication of a late joiner.
    FVoxelIntBox Updated;
    bool bHasBounds = false;
    while (AppliedExcavationEdits < ExcavationEdits.Num())
    {
        const auto& Edit = ExcavationEdits[AppliedExcavationEdits++];
        FVoxelIntBox Bounds;
        UVoxelSphereTools::RemoveSphere(VoxelGround, FVector(Edit.Center), Edit.Radius, nullptr, &Bounds, false, false, false);
        Updated = bHasBounds ? Updated.Union(Bounds) : Bounds;
        bHasBounds = true;
    }
    if (bHasBounds) VoxelGround->GetLODManager().UpdateBounds(Updated);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("GlistDigVoxelTest")))
    {
        float Shaft = 0.f;
        float Gallery = 0.f;
        UVoxelDataTools::GetValue(Shaft, VoxelGround, FIntVector(0,0,-13));
        UVoxelDataTools::GetValue(Gallery, VoxelGround, FIntVector(0,14,-27));
        UE_LOG(LogTemp, Display, TEXT("GLIST_VOXEL_REPLAY site=%s edits=%d shaft=%.5f gallery=%.5f"),
            *GetName(), AppliedExcavationEdits, Shaft, Gallery);
        FTimerHandle CollisionTimer;
        GetWorldTimerManager().SetTimer(CollisionTimer, FTimerDelegate::CreateWeakLambda(this, [this]
        {
            const FVector Lower = GetActorLocation() - FVector(0, 0, 218);
            const FVector End = Lower + GetActorRightVector() * 155.;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistVoxelReplayCollision), true);
            const bool bBlocked = GetWorld()->SweepTestByProfile(Lower, End, FQuat::Identity, TEXT("Pawn"),
                FCollisionShape::MakeCapsule(34.f, 90.f), Query);
            UE_LOG(LogTemp, Display, TEXT("GLIST_VOXEL_REPLAY_COLLISION site=%s clear=%d"), *GetName(), !bBlocked);
        }), 2.5f, false);
    }
#endif
}

void AGlistDigSite::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Reason == EEndPlayReason::Destroyed && IsValid(VoxelGround)) VoxelGround->Destroy();
    Super::EndPlay(Reason);
}
