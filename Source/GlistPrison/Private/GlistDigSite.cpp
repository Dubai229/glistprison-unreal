#include "GlistDigSite.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GeometryCollection/GeometryCollectionActor.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "GlistCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "VoxelWorld.h"

#if !UE_BUILD_SHIPPING
void RunGlistDigValidation(AGlistDigSite& Site);
#endif

namespace
{
constexpr int32 Grid = 4;
constexpr double TileWidth = 24.;
constexpr uint16 AllTiles = 0xffff;

bool HasSight(const AGlistCharacter& Player, const AActor* Target, const FVector& Position, const FRotator& View, float Range)
{
    const FVector Eye = Player.GetPawnViewLocation();
    const FVector Offset = Position - Eye;
    if (View.ContainsNaN() || Offset.SizeSquared() > FMath::Square(Range)
        || FVector::DotProduct(Offset.GetSafeNormal(), View.Vector()) < .80) return false;
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDigInteraction), true, &Player);
    return !Player.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Position, ECC_Visibility, Query) || Hit.GetActor() == Target;
}

void SetPiece(UStaticMeshComponent& Piece, bool bActive)
{
    Piece.SetVisibility(bActive);
    Piece.SetCollisionEnabled(bActive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
}

AGlistDigTool::AGlistDigTool()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ToolRoot")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
    Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
    Neck = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Socket"));
    for (auto* Part : {Handle.Get(), Head.Get(), Neck.Get()})
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionProfileName(TEXT("BlockAll"));
        Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }
    Handle->SetStaticMesh(Cylinder.Object);
    Neck->SetStaticMesh(Cylinder.Object);
    Head->SetStaticMesh(Cube.Object);
}

void AGlistDigTool::BeginPlay()
{
    Super::BeginPlay();
    PickupLocation = GetActorLocation();
    PickupRotation = GetActorRotation();
    const bool bShovel = Kind == EGlistDigTool::Shovel;
    Handle->SetRelativeScale3D(bShovel ? FVector(.038,.038,.70) : FVector(.043,.043,.31));
    Head->SetRelativeLocation(FVector(0,0,bShovel ? 45 : 17));
    Head->SetRelativeScale3D(bShovel ? FVector(.20,.045,.24) : FVector(.18,.085,.075));
    Neck->SetRelativeLocation(FVector(0,0,bShovel ? 33 : 12));
    Neck->SetRelativeScale3D(FVector(.052,.052,.10));
    if (MeshOverride)
    {
        Head->SetStaticMesh(MeshOverride);
        Head->SetRelativeTransform(ModelOffset);
        SetPiece(*Handle, false);
        SetPiece(*Neck, false);
    }
    if (!MeshOverride && Steel) { Head->SetMaterial(0, Steel); Neck->SetMaterial(0, Steel); }
    if (HandleFinish) Handle->SetMaterial(0, HandleFinish);
    OnRep_Holder();
}

bool AGlistDigTool::CanPickUp(const AGlistCharacter& Player, const FRotator& View) const
{
    return !IsValid(Holder) && HasSight(Player, this, GetActorLocation(), View, PickupRange);
}

bool AGlistDigTool::TryPickUp(AGlistCharacter& Player, const FRotator& View)
{
    if (!HasAuthority() || !CanPickUp(Player, View)) return false;
    if (auto* Previous = Player.GetDigTool()) Previous->Drop();
    Holder = &Player;
    Player.SetDigTool(this);
    OnRep_Holder();
    ForceNetUpdate();
    return true;
}

void AGlistDigTool::Drop()
{
    if (!HasAuthority()) return;
    if (IsValid(Holder)) Holder->SetDigTool(nullptr);
    Holder = nullptr;
    OnRep_Holder();
    ForceNetUpdate();
}

void AGlistDigTool::OnRep_Holder()
{
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (IsValid(Holder))
    {
        UpdateHeldPose(0.f);
    }
    else
    {
        SetActorLocationAndRotation(PickupLocation, PickupRotation);
        if (MeshOverride) Head->SetRelativeTransform(ModelOffset);
    }
    SetActorEnableCollision(!IsValid(Holder));
}

void AGlistDigTool::UpdateHeldPose(float Gesture)
{
    if (!IsValid(Holder)) return;
    const bool bFirstPerson = Holder->IsLocallyControlled() && Holder->bFirstPerson;
    USceneComponent* Parent = bFirstPerson ? static_cast<USceneComponent*>(Holder->FirstPersonCamera.Get()) : Holder->GetMesh();
    const FName Socket = bFirstPerson ? NAME_None : FName(TEXT("mixamorig_RightHand"));
    if (GetRootComponent()->GetAttachParent() != Parent)
        AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
    const bool bShovel = Kind == EGlistDigTool::Shovel;
    if (MeshOverride && bShovel)
    {
        FTransform Held = ModelOffset;
        Held.SetRotation(FQuat(FVector::ForwardVector, UE_PI) * Held.GetRotation());
        Held.AddToTranslation(FVector(0,0,17));
        Head->SetRelativeTransform(Held);
    }
    if (bFirstPerson)
    {
        SetActorRelativeLocation(FVector(33. + (bShovel ? 20. : 13.) * Gesture, 23., -31. + (bShovel ? -4. : 9.) * Gesture));
        SetActorRelativeRotation(FRotator(-7. - (bShovel ? 58. : 80.) * Gesture, -21., 12.));
    }
    else
    {
        SetActorRelativeLocation(FVector(0, 5, 9));
        SetActorRelativeRotation(FRotator(0, 0, 90));
    }
}

bool AGlistDigTool::TryUse(AGlistCharacter& Player, const FRotator& View)
{
    if (!HasAuthority() || Holder != &Player || View.ContainsNaN() || GetWorld()->GetTimeSeconds() < NextUse)
        return false;
    NextUse = GetWorld()->GetTimeSeconds() + FMath::Max(.15f, Cooldown);
    const FVector Eye = Player.GetPawnViewLocation();
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDigHit), true, &Player);
    const FVector End = Eye + View.Vector() * WorkRange;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Query);
    Player.NotifyDigGesture(bHit ? Hit.ImpactPoint : End);
    if (!bHit) return false;
    AActor* HitActor = Hit.GetActor();
    auto* Site = Cast<AGlistDigSite>(HitActor);
    if (!Site && IsValid(HitActor)) Site = Cast<AGlistDigSite>(HitActor->GetOwner());
    if (!Site || !Site->ApplyTool(Kind, Power, Hit)) return false;
    return true;
}

void AGlistDigTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AGlistDigTool, Holder);
}

AGlistDigSite::AGlistDigSite()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DigSiteRoot")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    const auto Box = [&](FName Name, const FVector& Center, const FVector& Size)
    {
        auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Piece->SetupAttachment(RootComponent);
        Piece->SetStaticMesh(Cube.Object);
        Piece->SetRelativeLocation(Center);
        Piece->SetRelativeScale3D(Size / 100.);
        Piece->SetCollisionProfileName(TEXT("BlockAll"));
        return Piece;
    };
    Cover = Box(TEXT("IntactFloor"), FVector(0,0,-12), FVector(96,96,24));
    BrokenRim = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BrokenRim"));
    BrokenRim->SetupAttachment(RootComponent);
    BrokenRim->SetCollisionProfileName(TEXT("BlockAll"));
    SetPiece(*BrokenRim, false);
    SoilFloor = Box(TEXT("Soil"), FVector(0,0,-46), FVector(96,96,16));
    SoilSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SoilSurface"));
    SoilSurface->SetupAttachment(RootComponent);
    SoilSurface->SetCollisionProfileName(TEXT("NoCollision"));
    SoilSurface->SetVisibility(false);
    for (int32 Tile = 0; Tile < Grid * Grid; ++Tile)
        Tiles.Add(Box(*FString::Printf(TEXT("ConcreteTile%02d"),Tile),
            FVector((Tile%Grid-1.5)*TileWidth,(Tile/Grid-1.5)*TileWidth,-10.),FVector(TileWidth,TileWidth,20.)));
    Tunnel.Add(Box(TEXT("ShaftNorth"), FVector(52,0,-171), FVector(8,108,331)));
    Tunnel.Add(Box(TEXT("ShaftSouth"), FVector(-52,0,-171), FVector(8,108,331)));
    Tunnel.Add(Box(TEXT("ShaftWest"), FVector(0,-52,-171), FVector(96,8,331)));
    Tunnel.Add(Box(TEXT("ExitShaftLip"), FVector(0,52,-23), FVector(96,8,34)));
    Tunnel.Add(Box(TEXT("TunnelFloor"), FVector(0,118,-346), FVector(145,333,20)));
    Tunnel.Add(Box(TEXT("TunnelLeft"), FVector(68,160,-174), FVector(10,220,325)));
    Tunnel.Add(Box(TEXT("TunnelRight"), FVector(-68,160,-174), FVector(10,220,325)));
    Tunnel.Add(Box(TEXT("TunnelEnd"), FVector(0,270,-174), FVector(145,10,325)));
    Tunnel.Add(Box(TEXT("TunnelRoof"), FVector(0,163,-16), FVector(145,226,16)));
    for (UStaticMeshComponent* Part : Tunnel)
    {
        if (Part->GetFName() == TEXT("TunnelFloor")) continue;
        auto* Surface = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%sRock"), *Part->GetName()));
        Surface->SetupAttachment(Part);
        Surface->SetCollisionProfileName(TEXT("NoCollision"));
        Surface->SetVisibility(false);
        TunnelDecor.Add(Surface);
    }
    TunnelLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TunnelLight"));
    TunnelLight->SetupAttachment(RootComponent);
    TunnelLight->SetRelativeLocation(FVector(0,125,-92));
    TunnelLight->SetIntensity(18.f);
    TunnelLight->SetAttenuationRadius(245.f);
    TunnelLight->SetLightColor(FLinearColor(1.f,.72f,.48f));
    TunnelLight->SetCastShadows(false);
    TunnelLight->SetVisibility(false);
    ImpactAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("ImpactAttenuation"));
    ImpactAttenuation->Attenuation.AttenuationShapeExtents = FVector(130.,0.,0.);
    ImpactAttenuation->Attenuation.FalloffDistance = 650.f;
}

void AGlistDigSite::BeginPlay()
{
    Super::BeginPlay();
    if (Toilet)
    {
        ClosedToilet = Toilet->GetActorLocation();
        Toilet->GetRootComponent()->SetMobility(EComponentMobility::Movable);
    }
    if (Concrete)
    {
        Cover->SetMaterial(0, Concrete);
        for (UStaticMeshComponent* Tile : Tiles) Tile->SetMaterial(0, FractureTop ? FractureTop : Concrete);
    }
    if (Earth)
    {
        SoilFloor->SetMaterial(0, Earth);
        SoilSurface->SetMaterial(0, Earth);
        for (UStaticMeshComponent* Part : Tunnel) Part->SetMaterial(0, Earth);
        for (UStaticMeshComponent* Part : TunnelDecor) Part->SetMaterial(0, Earth);
    }
    if (FractureMeshes.Num() == Tiles.Num())
        for (int32 Index = 0; Index < Tiles.Num(); ++Index)
            if (FractureMeshes[Index]) Tiles[Index]->SetStaticMesh(FractureMeshes[Index]);
    if (BrokenRimMesh) BrokenRim->SetStaticMesh(BrokenRimMesh);
    if (TunnelRockMesh)
        for (UStaticMeshComponent* Part : TunnelDecor) Part->SetStaticMesh(TunnelRockMesh);
    OnRep_State();
    if (HasAuthority()) GetWorldTimerManager().SetTimerForNextTick(this, &AGlistDigSite::SelectSite);
}

void AGlistDigSite::SelectSite()
{
    TArray<AGlistDigSite*> Sites;
    for (TActorIterator<AGlistDigSite> It(GetWorld()); It; ++It)
    {
        if (It->State.bActiveSite) return;
        if (IsValid(It->Toilet)) Sites.Add(*It);
    }
    if (Sites.IsEmpty()) return;
    int32 SiteIndex = FMath::RandHelper(Sites.Num());
#if !UE_BUILD_SHIPPING
    int32 TestIndex = INDEX_NONE;
    if (FParse::Param(FCommandLine::Get(), TEXT("GlistDigTest")) &&
        FParse::Value(FCommandLine::Get(), TEXT("GlistDigTestSite="), TestIndex) && Sites.IsValidIndex(TestIndex))
    {
        Sites.Sort([](const AGlistDigSite& A, const AGlistDigSite& B) { return A.GetName() < B.GetName(); });
        SiteIndex = TestIndex;
    }
#endif
    AGlistDigSite* Chosen = Sites[SiteIndex];
    Chosen->State.bActiveSite = true;
    Chosen->OnRep_State();
    Chosen->ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_SITE selected=%s candidates=%d"), *Chosen->GetName(), Sites.Num());
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("GlistDigTest")))
    {
        FTimerHandle ValidationTimer;
        Chosen->GetWorldTimerManager().SetTimer(ValidationTimer,
            FTimerDelegate::CreateWeakLambda(Chosen, [Chosen] { RunGlistDigValidation(*Chosen); }), 10.f, false);
    }
#endif
}

bool AGlistDigSite::IsTunnelOpen() const
{
    if (bUseVoxelGround) return State.bActiveSite && State.Broken == AllTiles && State.Soil > 0;
    return State.bActiveSite && State.Broken == AllTiles && State.Soil >= RequiredSoil;
}

float AGlistDigSite::GetDigProgress() const
{
    return FMath::Clamp(float(State.Soil) / FMath::Max(RequiredSoil, 1), 0.f, 1.f);
}

float AGlistDigSite::GetConcreteProgress() const
{
    return FPlatformMath::CountBits(State.Broken) / float(Grid*Grid);
}

AActor* AGlistDigSite::FindFutureTunnelExit() const
{
    TArray<AActor*> Markers;
    UGameplayStatics::GetAllActorsWithTag(this, TEXT("Dig.SharedExit"), Markers);
    return Markers.Num() == 1 ? Markers[0] : nullptr;
}

FVector AGlistDigSite::GetToiletLocation() const
{
    return Toilet ? Toilet->GetActorLocation() + FVector(0,0,15) : GetActorLocation();
}

bool AGlistDigSite::CanMoveToilet(const AGlistCharacter& Player, const FRotator& View) const
{
    return CanClimbOut(Player) || (IsValid(Toilet) && HasSight(Player, Toilet, GetToiletLocation(), View, ToiletUseRange));
}

bool AGlistDigSite::CanClimbOut(const AGlistCharacter& Player) const
{
    const FVector Offset = Player.GetActorLocation() - GetActorLocation();
    return IsTunnelOpen() && Offset.Z < -60. && Offset.Z > -330. && Offset.SizeSquared2D() < FMath::Square(60.);
}

bool AGlistDigSite::TryMoveToilet(AGlistCharacter& Player, const FRotator& View)
{
    if (!HasAuthority() || !CanMoveToilet(Player, View))
    {
#if !UE_BUILD_SHIPPING
        if (FParse::Param(FCommandLine::Get(), TEXT("GlistDigTest")))
            UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST sight=%s eye=%s target=%s"), *GetName(), *Player.GetPawnViewLocation().ToString(), *GetToiletLocation().ToString());
#endif
        return false;
    }
    if (CanClimbOut(Player))
    {
        const auto* Capsule = Player.GetCapsuleComponent();
        const FVector Surface = GetActorLocation() + FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+8);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDigClimb), false, &Player);
        Query.AddIgnoredActor(this);
        const double Inward = FMath::Sign(ToiletOffset.X);
        for (const FVector& Side : {FVector(Inward*34,195,0), FVector(Inward*67,170,0),
             FVector(Inward*130,155,0), FVector(Inward*130,0,0), FVector(0,135,0), FVector(0,-135,0)})
        {
            const FVector Candidate = Surface + Side;
            FHitResult Floor;
            const FVector Foot = Candidate - FVector(0,0,Capsule->GetScaledCapsuleHalfHeight());
            if (GetWorld()->LineTraceSingleByChannel(Floor, Foot + FVector(0,0,10), Foot - FVector(0,0,26), ECC_Visibility, Query)
                && Floor.Normal.Z > .65
                && !GetWorld()->OverlapBlockingTestByProfile(Candidate,FQuat::Identity,Capsule->GetCollisionProfileName(),Capsule->GetCollisionShape(),Query))
                return Player.SetActorLocation(Candidate,false,nullptr,ETeleportType::TeleportPhysics);
        }
        return false;
    }
    const FVector From = Toilet->GetActorLocation();
    const FVector To = ClosedToilet + (State.bToiletMoved ? FVector::ZeroVector : ToiletOffset);
    FVector Center, Extent;
    Toilet->GetActorBounds(true, Center, Extent);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistToiletClearance), false, Toilet);
    Query.AddIgnoredActor(this);
    FHitResult Blocker;
    if (GetWorld()->SweepSingleByChannel(Blocker, Center, Center + To - From, FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeBox(Extent * .76), Query))
    {
#if !UE_BUILD_SHIPPING
        if (FParse::Param(FCommandLine::Get(), TEXT("GlistDigTest")))
            UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST blockage=%s %s extent=%s"), *GetName(), *GetNameSafe(Blocker.GetActor()), *Extent.ToString());
#endif
        return false;
    }
    State.bToiletMoved = !State.bToiletMoved;
    OnRep_State();
    ForceNetUpdate();
    return true;
}

void AGlistDigSite::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Target = State.bToiletMoved ? 1.f : 0.f;
    ToiletAlpha = FMath::FInterpConstantTo(ToiletAlpha, Target, DeltaSeconds, 1.65f);
    if (Toilet) Toilet->SetActorLocation(ClosedToilet + ToiletOffset * FMath::SmoothStep(0.f,1.f,ToiletAlpha));
    if (ToiletAlpha == Target) SetActorTickEnabled(false);
}

bool AGlistDigSite::ApplyTool(EGlistDigTool Kind, int32 Power, const FHitResult& Hit)
{
    if (!HasAuthority() || !State.bActiveSite || !State.bToiletMoved || ToiletAlpha < .98f) return false;
    int32 FracturedTile = INDEX_NONE;
    if (Kind == EGlistDigTool::Hammer)
    {
        const int32 Index = Tiles.IndexOfByPredicate([&](const auto& Tile) { return Tile.Get() == Hit.GetComponent(); });
        if (Index == INDEX_NONE || (State.Broken & (1u << Index))) return false;
        TileDamage[Index] += FMath::Clamp(Power, 1, FMath::Max(1, HitsPerTile - 1));
        State.Cracked |= 1u << Index;
        if (TileDamage[Index] >= HitsPerTile)
        {
            State.Broken |= 1u << Index;
            FracturedTile = Index;
        }
    }
    else if (bUseVoxelGround)
    {
        if (State.Broken != AllTiles || !Excavate(Hit, Power)) return false;
    }
    else
    {
        if (IsTunnelOpen() || State.Broken != AllTiles || Hit.GetComponent() != SoilFloor) return false;
        State.Soil = FMath::Min(RequiredSoil, State.Soil + FMath::Max(1, Power));
    }
    OnRep_State();
    MulticastImpact(Hit.ImpactPoint, Kind, FracturedTile);
    ForceNetUpdate();
    return true;
}

void AGlistDigSite::OnRep_State()
{
    EnsureVoxelGround();
    const bool bExposed = State.bActiveSite && State.bToiletMoved;
    const bool bVoxelReady = IsValid(VoxelGround) && VoxelGround->IsLoaded();
    SetPiece(*Cover, !bExposed);
    Cover->SetVisibility(!bExposed || State.Cracked == 0);
    BrokenRim->SetRelativeLocation(FVector(0,0,-.8));
    BrokenRim->SetVisibility(BrokenRimMesh && bExposed && State.Broken == AllTiles);
    SetPiece(*SoilFloor, State.bActiveSite && (bUseVoxelGround ? !bVoxelReady : !IsTunnelOpen()));
    SoilFloor->SetRelativeLocation(FVector(0,0,-46. - 77. * GetDigProgress()));
    if (!ExcavationMeshes.IsEmpty())
    {
        const int32 Stage = FMath::FloorToInt(GetDigProgress() * (ExcavationMeshes.Num() - 1));
        if (ExcavationMeshes[Stage])
        {
            SoilFloor->SetVisibility(false);
            SoilSurface->SetStaticMesh(ExcavationMeshes[Stage]);
            SoilSurface->SetRelativeLocation(SoilFloor->GetRelativeLocation());
            SoilSurface->SetVisibility(State.bActiveSite && (bUseVoxelGround ? !bVoxelReady : !IsTunnelOpen()));
        }
    }
    for (int32 Index = 0; Index < Tiles.Num(); ++Index)
    {
        auto& Tile = *Tiles[Index];
        const uint16 Bit = 1u << Index;
        SetPiece(Tile, bExposed && !(State.Broken & Bit));
        if (State.Cracked == 0) Tile.SetVisibility(false);
        const bool bCustomShape = FractureMeshes.IsValidIndex(Index) && Tile.GetStaticMesh() == FractureMeshes[Index];
        const double EdgeScale = (State.Cracked & Bit) ? .976 : 1.;
        Tile.SetRelativeScale3D(bCustomShape ? FVector(EdgeScale, EdgeScale, 1.) : FVector(.24 * EdgeScale, .24 * EdgeScale, .20));
    }
    for (UStaticMeshComponent* Part : Tunnel) SetPiece(*Part, State.bActiveSite);
    if (TunnelRockMesh)
        for (UStaticMeshComponent* Part : TunnelDecor)
        {
            Part->GetAttachParent()->SetVisibility(false);
            Part->SetVisibility(State.bActiveSite);
        }
    TunnelLight->SetVisibility(IsTunnelOpen() && State.bToiletMoved);
#if !UE_BUILD_SHIPPING
    if (GetNetMode() == NM_Client && IsTunnelOpen() && FParse::Param(FCommandLine::Get(), TEXT("GlistDigTest")))
        UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_TEST REPLICATED site=%s concrete=%d soil=%d"),
            *GetName(), State.Broken, State.Soil);
#endif
    if (Toilet && ToiletAlpha != (State.bToiletMoved ? 1.f : 0.f)) SetActorTickEnabled(true);
    OnDigStateChanged.Broadcast(State);
}

void AGlistDigSite::MulticastImpact_Implementation(FVector_NetQuantize Point, EGlistDigTool Tool, int32 FracturedTile)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    const bool bConcrete = Tool == EGlistDigTool::Hammer;
    if (auto* System = bConcrete ? ConcreteDust.Get() : SoilDust.Get())
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Point, FRotator(90,0,0), FVector(.22));
    if (auto* Sound = bConcrete ? ConcreteHit.Get() : SoilHit.Get())
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Point, FRotator::ZeroRotator, 1.f, 1.f, 0.f, ImpactAttenuation);
    const bool bFractured = Tiles.IsValidIndex(FracturedTile);
    if (bFractured && ConcreteFragments && FragmentsPerTile > 0)
    {
        const FTransform Transform(GetActorRotation(), Tiles[FracturedTile]->GetComponentLocation() + FVector(0,0,9));
        if (auto* Actor = GetWorld()->SpawnActorDeferred<AGeometryCollectionActor>(
            AGeometryCollectionActor::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        {
            Actor->SetReplicates(false);
            auto* Collection = Actor->GetGeometryCollectionComponent();
            Collection->SetRestCollection(ConcreteFragments);
            Collection->SetCollisionProfileName(TEXT("PhysicsActor"));
            Collection->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
            Collection->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
            Collection->SetSimulatePhysics(true);
            Actor->FinishSpawning(Transform);
            Actor->SetLifeSpan(5.f);
            const FVector Hit = Point;
            GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Actor, [Collection, Hit]
            {
                for (int32 Bone = 0; Bone < 4; ++Bone)
                {
                    const FVector Spread(FMath::FRandRange(-33.,33.), FMath::FRandRange(-33.,33.), 60.);
                    const FVector Away = (Collection->GetComponentLocation() - Hit).GetSafeNormal2D() * 45.;
                    Collection->ApplyLinearVelocity(Bone, Away + Spread);
                }
            }));
            return;
        }
    }
    const int32 Count = bFractured ? FMath::Clamp(FragmentsPerTile, 0, 8) : 2;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        auto* Chunk = GetWorld()->SpawnActor<AStaticMeshActor>(Point + FVector(0,0,6), FRotator::ZeroRotator);
        if (!Chunk) continue;
        auto* Mesh = Chunk->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(LooseDebris ? LooseDebris.Get() : Cover->GetStaticMesh().Get());
        Mesh->SetMaterial(0, bConcrete ? Concrete : Earth);
        const double Scale = LooseDebris ? FMath::FRandRange(.45, .90) : (bFractured ? FMath::FRandRange(.045,.10) : .016);
        Mesh->SetWorldScale3D(FVector(Scale, Scale * FMath::FRandRange(.75,1.), Scale));
        Mesh->SetWorldRotation(FRotator(FMath::FRandRange(-40.,40.),FMath::FRandRange(0.,360.),0.));
        Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
        Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
        Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
        Mesh->SetSimulatePhysics(true);
        Mesh->AddImpulse(FVector(FMath::FRandRange(-45.f,45.f),FMath::FRandRange(-45.f,45.f),FMath::FRandRange(45.f,105.f)), NAME_None, true);
        Chunk->SetLifeSpan(bFractured ? 5.f : 1.f);
    }
}

void AGlistDigSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AGlistDigSite, State);
    DOREPLIFETIME(AGlistDigSite, ExcavationEdits);
}
