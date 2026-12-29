#include "GlistEyeLookComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

namespace
{
const FName EyeX(TEXT("GlistEyeX"));
const FName EyeY(TEXT("GlistEyeY"));

bool IsGazeVisible(UWorld& World, const FVector& Origin, const FVector& Point, const AActor& Owner, const AActor& Target)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistEyeLook), true, &Owner);
    Query.AddIgnoredActor(&Target);
    FHitResult Hit;
    if (!World.LineTraceSingleByChannel(Hit, Origin, Point, ECC_Visibility, Query)) return true;

    // The thin door leaf has a separate blocking volume for movement.
    // Let a sight line continue through that volume so eyes work across closed bars.
    AActor* Blocker = Hit.GetActor();
    if (!Blocker || !Blocker->ActorHasTag(TEXT("CellRelease.Collision"))) return false;
    Query.AddIgnoredActor(Blocker);
    return !World.LineTraceSingleByChannel(Hit, Origin, Point, ECC_Visibility, Query);
}
}

UGlistEyeLookComponent::UGlistEyeLookComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);
}

void UGlistEyeLookComponent::BindEyeMaterial(USkeletalMeshComponent* Mesh, UMaterialInterface* MaterialOverride, int32 MaterialSlot)
{
    EyeMaterial = nullptr;
    if (!Mesh || MaterialSlot < 0 || MaterialSlot >= Mesh->GetNumMaterials() || GetNetMode() == NM_DedicatedServer) return;
    auto* Material = MaterialOverride ? MaterialOverride : Mesh->GetMaterial(MaterialSlot);
    float Value = 0.f;
    if (!Material || !Material->GetScalarParameterValue(FMaterialParameterInfo(EyeX), Value)) return;
    EyeMaterial = Mesh->CreateDynamicMaterialInstance(MaterialSlot, Material);
    if (EyeMaterial)
    {
        EyeMaterial->SetScalarParameterValue(EyeX, CurrentGaze.X);
        EyeMaterial->SetScalarParameterValue(EyeY, CurrentGaze.Y);
    }
}

FVector UGlistEyeLookComponent::GetEyeOrigin() const
{
    if (const auto* Pawn = Cast<APawn>(GetOwner())) return Pawn->GetPawnViewLocation();
    return GetOwner()->GetActorLocation() + FVector(0., 0., StandingEyeHeight);
}

void UGlistEyeLookComponent::FindGaze()
{
    UWorld* World = GetWorld();
    AActor* Owner = GetOwner();
    const FVector Origin = GetEyeOrigin();
    const FQuat Facing = Owner->GetActorQuat();
    double BestScore = FMath::Square(LookDistance);
    FVector BestDirection = FVector::ZeroVector;
    AActor* BestTarget = nullptr;

    const auto Consider = [&](AActor* Other, const FVector& OtherEyes)
    {
        if (!IsValid(Other) || Other == Owner) return;
        const FVector Delta = OtherEyes - Origin;
        const double DistanceSquared = Delta.SizeSquared();
        const FVector Local = Facing.UnrotateVector(Delta.GetSafeNormal());
        const double Score = DistanceSquared * (LastTarget == Other ? .84 : 1.);
        if (Local.X < .36 || DistanceSquared > FMath::Square(LookDistance) || Score >= BestScore) return;
        if (!IsGazeVisible(*World, Origin, OtherEyes, *Owner, *Other)) return;
        BestDirection = Local;
        BestScore = Score;
        BestTarget = Other;
    };

    for (auto It = World->GetPlayerControllerIterator(); It; ++It)
        if (const APlayerController* Controller = It->Get())
            if (APawn* Pawn = Controller->GetPawn())
                Consider(Pawn, Pawn->GetPawnViewLocation());

    // A placed stand-in makes the same behaviour testable in a solo session.
    if (!BestTarget && Owner->IsA<APawn>())
        for (TActorIterator<AGlistEyeLookStandin> It(World); It; ++It)
            Consider(*It, It->GetActorLocation() + FVector(0., 0., It->EyeLook->StandingEyeHeight));

    LastTarget = BestTarget;
    const FRotator Aim = BestDirection.Rotation();
    const FVector2D Next = BestTarget
        ? FVector2D(FMath::Clamp(Aim.Yaw / FMath::Max(MaxYaw, 1.f), -1.f, 1.f),
            FMath::Clamp(Aim.Pitch / FMath::Max(MaxPitch, 1.f), -1.f, 1.f))
        : FVector2D::ZeroVector;
    if (Next.IsZero() || !TargetGaze.Equals(Next, .025))
        TargetGaze = Next;
}

void UGlistEyeLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (GetOwner()->HasAuthority())
    {
        TimeUntilSearch -= DeltaTime;
        if (TimeUntilSearch <= 0.f)
        {
            FindGaze();
            TimeUntilSearch = .12f;
        }
    }
    if (CurrentGaze.Equals(TargetGaze, .001)) return;

    CurrentGaze = FMath::Lerp(CurrentGaze, TargetGaze, 1.0 - FMath::Exp(-11.0 * DeltaTime));
    if (CurrentGaze.Equals(TargetGaze, .001)) CurrentGaze = TargetGaze;
    if (EyeMaterial)
    {
        EyeMaterial->SetScalarParameterValue(EyeX, CurrentGaze.X);
        EyeMaterial->SetScalarParameterValue(EyeY, CurrentGaze.Y);
    }
}

void UGlistEyeLookComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UGlistEyeLookComponent, TargetGaze);
}

AGlistEyeLookStandin::AGlistEyeLookStandin()
{
    bReplicates = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(GetRootComponent());
    Body->SetCollisionProfileName(TEXT("NoCollision"));
    EyeLook = CreateDefaultSubobject<UGlistEyeLookComponent>(TEXT("EyeLook"));
}

void AGlistEyeLookStandin::BeginPlay()
{
    Super::BeginPlay();
    EyeLook->BindEyeMaterial(Body, EyeMaterialOverride);
    if (IdleAnimation && GetNetMode() != NM_DedicatedServer)
        Body->PlayAnimation(IdleAnimation, true);
}
