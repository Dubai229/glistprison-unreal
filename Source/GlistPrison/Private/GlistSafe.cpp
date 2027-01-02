#include "GlistSafe.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GlistActionAudio.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
constexpr float SafeReach = 205.f;
constexpr int32 DialDirections[] = {-1, 1, -1};

}

AGlistSafe::AGlistSafe()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    SetNetUpdateFrequency(25.f);

    auto MakePart = [this](FName Name, UStaticMeshComponent* Parent, FName Profile)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        if (Parent) Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionProfileName(Profile);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    Body = MakePart(TEXT("Body"), nullptr, TEXT("BlockAll"));
    SetRootComponent(Body);
    Liner = MakePart(TEXT("Liner"), Body, TEXT("NoCollision"));
    Door = MakePart(TEXT("Door"), Body, TEXT("BlockAllDynamic"));
    Handle = MakePart(TEXT("Handle"), Door, TEXT("NoCollision"));
    Dial = MakePart(TEXT("Dial"), Door, TEXT("NoCollision"));
    Drawer = MakePart(TEXT("Drawer"), Body, TEXT("NoCollision"));
    for (int32 Index = 0; Index < 3; ++Index)
        Bolts.Add(MakePart(*FString::Printf(TEXT("Bolt%d"), Index + 1), Door, TEXT("NoCollision")));
    for (int32 Index = 0; Index < 12; ++Index)
        Keys.Add(MakePart(*FString::Printf(TEXT("Key%d"), Index), Door, TEXT("NoCollision")));
    for (UStaticMeshComponent* Part : {Handle.Get(), Dial.Get(), Drawer.Get()})
    {
        Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Part->SetCollisionResponseToAllChannels(ECR_Ignore);
        Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    }
    for (auto& Key : Keys)
    {
        Key->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Key->SetCollisionResponseToAllChannels(ECR_Ignore);
        Key->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    }
    KeypadLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeypadLight"));
    KeypadLight->SetupAttachment(Door);
    KeypadLight->SetMobility(EComponentMobility::Movable);
    KeypadLight->SetAttenuationRadius(16.f);
    KeypadLight->SetIntensity(0.f);
    KeypadLight->SetCastShadows(false);
}

void AGlistSafe::BeginPlay()
{
    Super::BeginPlay();
    DrawerOrigin = Drawer->GetRelativeLocation();
    for (const auto& Bolt : Bolts) BoltOrigins.Add(Bolt->GetRelativeLocation());
    if (!IsWallSafe() || AppliedSite != INDEX_NONE) return;

    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    if (!HasAuthority()) return;

    TArray<int32> ValidSites;
    for (int32 Index = 0; Index < Sites.Num(); ++Index)
        if (IsValid(Sites[Index].Picture)) ValidSites.Add(Index);
    if (ValidSites.IsEmpty()) return;
    SelectedSite = ValidSites[FMath::RandHelper(ValidSites.Num())];
    OnRep_Site();
    ForceNetUpdate();
}

void AGlistSafe::OnRep_Site()
{
    if (!Sites.IsValidIndex(SelectedSite) || AppliedSite == SelectedSite) return;
    const auto& Site = Sites[SelectedSite];
    if (!IsValid(Site.Picture)) return;

    AppliedSite = SelectedSite;
    SetActorTransform(Site.Mount);
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    ClosedPicture = Site.Picture->GetActorTransform();
    for (AStaticMeshActor* Infill : Site.WallInfill)
    {
        if (!IsValid(Infill)) continue;
        Infill->SetActorHiddenInGame(true);
        Infill->SetActorEnableCollision(false);
    }
}

AGlistSafe* AGlistSafe::FindInView(const ACharacter& User, const FRotator& View, FHitResult& Hit)
{
    const FVector Eye = User.GetPawnViewLocation();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(GlistSafeUse), true, &User);
    if (!User.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * SafeReach, ECC_Visibility, Params))
        return nullptr;
    if (auto* Safe = Cast<AGlistSafe>(Hit.GetActor())) return Safe;
    for (TActorIterator<AGlistSafe> It(User.GetWorld()); It; ++It)
        if (It->Sites.IsValidIndex(It->SelectedSite) && It->Sites[It->SelectedSite].Picture == Hit.GetActor())
            return *It;
    return nullptr;
}

bool AGlistSafe::IsDial(const FHitResult& Hit) const
{
    return Hit.GetComponent() == Dial.Get();
}

bool AGlistSafe::IsKeypad(const FHitResult& Hit) const
{
    return IsWallSafe() && HasRevealedDoor() && !bReleased && KeypadStatus != 1 && Hit.GetActor() == this;
}

bool AGlistSafe::CanUseKeypad(const ACharacter& User) const
{
    if (!IsWallSafe() || !HasRevealedDoor() || bReleased || User.GetWorld() != GetWorld()) return false;
    const FVector Eye = User.GetPawnViewLocation();
    const FVector Target = Keys[5]->GetComponentLocation();
    if (FVector::DistSquared(Eye, Target) > FMath::Square(SafeReach)) return false;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistSafeKeypad), true, &User);
    FHitResult Hit;
    return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Query) || Hit.GetActor() == this;
}

const TCHAR* AGlistSafe::GetPrompt(const FHitResult& Hit) const
{
    if (Sites.IsValidIndex(SelectedSite) && Hit.GetActor() == Sites[SelectedSite].Picture)
        return bDoorOpen ? nullptr : bPictureOpen ? TEXT("Close the painting") : TEXT("Move the painting");
    if (!HasRevealedDoor()) return nullptr;
    if (IsKeypad(Hit)) return TEXT("Enter safe code");
    if (IsDial(Hit) && !bReleased && !bDialReady) return TEXT("Turn the dial");
    if (Hit.GetComponent() == Handle.Get() && !bDoorOpen)
    {
        if (AppliedDoor > .01f) return nullptr;
        if (IsWallSafe()) return bReleased ? TEXT("Lock with lever") : TEXT("Turn the lever");
        if (bReleased) return TEXT("Lock with handle");
        if (bDialReady) return TEXT("Turn the handle");
        return nullptr;
    }
    if (Hit.GetComponent() == Drawer.Get() && AppliedDoor >= .99f)
        return bDrawerOpen ? TEXT("Push in drawer") : TEXT("Pull out drawer");
    if (bReleased && !bDrawerOpen && AppliedDrawer <= .01f && (bDoorOpen || AppliedHandle >= .99f))
        return bDoorOpen ? TEXT("Close the safe") : TEXT("Open the safe");
    return nullptr;
}

bool AGlistSafe::CanTurnDial(const ACharacter& User) const
{
    if (bReleased || !Dial->GetStaticMesh() || User.GetWorld() != GetWorld() ||
        FVector::DistSquared(User.GetPawnViewLocation(), Dial->GetComponentLocation()) > FMath::Square(SafeReach)) return false;

    FCollisionQueryParams Params(SCENE_QUERY_STAT(GlistSafeDial), true, &User);
    FHitResult Hit;
    return !GetWorld()->LineTraceSingleByChannel(Hit, User.GetPawnViewLocation(), Dial->GetComponentLocation(),
        ECC_Visibility, Params) || Hit.GetActor() == this;
}

bool AGlistSafe::GetDialView(const ACharacter& User, FVector& Location, FRotator& Rotation, float& Fov) const
{
    if (!CanTurnDial(User)) return false;

    const FVector Face = Dial->Bounds.Origin;
    const FVector Outward = Door->GetRightVector();
    const float Distance = FMath::Max(26.f, Dial->Bounds.BoxExtent.Z * 4.1f);
    const FVector Desired = Face + Outward * Distance;
    Location = Desired;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistSafeDialCamera), true, &User);
    Query.AddIgnoredActor(this);
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit, Face, Desired, FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeSphere(2.f), Query))
        Location = Hit.Location - Outward * 2.f;

    const float Clearance = FVector::DotProduct(Location - Face, Outward);
    if (Clearance < 12.f) return false;
    Rotation = (Face - Location).Rotation();
    Fov = FMath::Min(85.f, FMath::RadiansToDegrees(2.f * FMath::Atan(Distance / Clearance * FMath::Tan(.50f))));
    return true;
}

void AGlistSafe::TurnDial(ACharacter& User, int32 Direction)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!HasAuthority() || bDialReady || (Direction != -1 && Direction != 1) ||
        Now < NextDialInput || !CanTurnDial(User)) return;
    if (DialUser.Get() != &User)
    {
        ResetCombination();
        DialUser = &User;
    }
    if (DialDirection != Direction)
    {
        if (bDialMoved && DialStep < 2 && DialDirection == DialDirections[DialStep] &&
            DialCode.IsValidIndex(DialStep) && DialMark == DialCode[DialStep])
            ++DialStep;
        else
            DialStep = 0;
        DialDirection = Direction;
    }
    DialMark = (DialMark + Direction + 100) % 100;
    bDialMoved = true;
    bDialReady = IsDialCodeReady();
    NextDialInput = Now + .026;
    const bool bCorrectMark = DialCode.IsValidIndex(DialStep) &&
        DialDirection == DialDirections[DialStep] && DialMark == DialCode[DialStep];
    MulticastDialClick(bCorrectMark);
    ForceNetUpdate();
}

void AGlistSafe::MulticastDialClick_Implementation(bool bCorrectMark)
{
    GlistAudio::Play(GetWorld(), bCorrectMark ? TEXT("SafeDialMatch") : TEXT("SafeDialClick"),
        Dial->GetComponentLocation(), bCorrectMark ? .30f : .22f);
}

bool AGlistSafe::IsDialCodeReady() const
{
    return DialStep == 2 && DialDirection == DialDirections[2] && DialCode.Num() == 3 && DialMark == DialCode[2];
}

void AGlistSafe::ResetCombination()
{
    DialDirection = DialStep = 0;
    bDialMoved = false;
    bDialReady = false;
    KeypadStatus = 0;
    KeypadAttempts.Reset();
}

int32 AGlistSafe::SubmitKeypad(ACharacter& User, const FString& Code)
{
    if (!HasAuthority() || !CanUseKeypad(User) || Code.IsEmpty() || Code.Len() > 8) return 0;
    for (const TCHAR Digit : Code) if (Digit < '0' || Digit > '9') return 0;
    if (KeypadStatus == 1) return 1;

    auto& Attempt = KeypadAttempts.FindOrAdd(&User);
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < Attempt.LockoutUntil) return 2;
    if (Code == KeypadCode)
    {
        KeypadStatus = 1;
        ForceNetUpdate();
        return 1;
    }
    KeypadStatus = -1;
    if (++Attempt.Failures >= 3)
    {
        Attempt.Failures = 0;
        Attempt.LockoutUntil = Now + 8.;
    }
    GetWorldTimerManager().SetTimer(KeypadFeedback, FTimerDelegate::CreateWeakLambda(this, [this]
    {
        if (KeypadStatus < 0) { KeypadStatus = 0; ForceNetUpdate(); }
    }), 1.2f, false);
    ForceNetUpdate();
    return Now < Attempt.LockoutUntil ? 2 : 0;
}

bool AGlistSafe::Use(ACharacter& User, const FHitResult& Hit)
{
    if (!HasAuthority() || !GetPrompt(Hit) || IsDial(Hit) || IsKeypad(Hit)) return false;
    if (Sites.IsValidIndex(SelectedSite) && Hit.GetActor() == Sites[SelectedSite].Picture)
    {
        bPictureOpen = !bPictureOpen;
    }
    else if (Hit.GetComponent() == Handle.Get() && !bDoorOpen)
    {
        if (AppliedDoor > .01f) return false;
        if (bReleased)
        {
            bReleased = false;
            ResetCombination();
            if (!IsWallSafe()) DialMark = 0;
        }
        else if ((IsWallSafe() && KeypadStatus == 1) || (!IsWallSafe() && bDialReady))
        {
            bReleased = true;
        }
        else
        {
            GlistAudio::Play(GetWorld(), TEXT("MetalDoor"), Hit.ImpactPoint, .14f, 1.45f);
            return false;
        }
    }
    else if (Hit.GetComponent() == Drawer.Get() && AppliedDoor >= .99f)
    {
        bDrawerOpen = !bDrawerOpen;
    }
    else if (bReleased && !bDrawerOpen && AppliedDrawer <= .01f && (bDoorOpen || AppliedHandle >= .99f))
    {
        bDoorOpen = !bDoorOpen;
    }
    else return false;

    GlistAudio::Play(GetWorld(), TEXT("MetalDoor"), Hit.ImpactPoint, .2f, 1.2f);
    ForceNetUpdate();
    return true;
}

void AGlistSafe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsWallSafe() && !Sites.IsValidIndex(SelectedSite)) return;

    auto Ease = [DeltaSeconds](float& Applied, bool bOpen, float Speed)
    {
        const float Next = FMath::FInterpConstantTo(Applied, bOpen ? 1.f : 0.f, DeltaSeconds, Speed);
        if (Next == Applied) return false;
        Applied = Next;
        return true;
    };
    if (Sites.IsValidIndex(SelectedSite) && Ease(AppliedPicture, bPictureOpen, 1.45f))
    {
        const auto& Site = Sites[SelectedSite];
        FTransform Transform = ClosedPicture;
        const FQuat Swing(FVector::UpVector, FMath::DegreesToRadians(Site.PictureSwing * AppliedPicture));
        Transform.SetLocation(Site.PictureHinge + Swing.RotateVector(ClosedPicture.GetLocation() - Site.PictureHinge));
        Transform.SetRotation(Swing * ClosedPicture.GetRotation());
        if (IsValid(Site.Picture)) Site.Picture->SetActorTransform(Transform);
    }
    if (Ease(AppliedDoor, bDoorOpen, 1.28f))
        Door->SetRelativeRotation(FRotator(0.f, DoorSwing * AppliedDoor, 0.f));
    if (Ease(AppliedHandle, bReleased, 2.7f))
    {
        Handle->SetRelativeRotation(FRotator(-62.f * AppliedHandle, 0.f, 0.f));
        for (int32 Index = 0; Index < BoltOrigins.Num(); ++Index)
            Bolts[Index]->SetRelativeLocation(BoltOrigins[Index] - FVector(2.6f * AppliedHandle, 0.f, 0.f));
    }
    if (Ease(AppliedDrawer, bDrawerOpen, 1.8f))
        Drawer->SetRelativeLocation(DrawerOrigin + FVector(0.f, 29.f * AppliedDrawer, 0.f));
    if (Dial->GetStaticMesh())
    {
        const float Angle = FMath::FixedTurn(AppliedDial, DialMark * 3.6f, DeltaSeconds * 400.f);
        if (Angle != AppliedDial)
        {
            AppliedDial = Angle;
            Dial->SetRelativeRotation(FRotator(Angle, 0.f, 0.f));
        }
    }
    const float TargetIntensity = KeypadStatus ? 3.f : 0.f;
    if (DisplayStatus != KeypadStatus)
    {
        DisplayStatus = KeypadStatus;
        KeypadLight->SetLightColor(KeypadStatus > 0 ? FLinearColor(.025f, 1.f, .08f) : FLinearColor(1.f, .045f, .013f));
        KeypadLight->SetIntensity(TargetIntensity);
    }
}

void AGlistSafe::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AGlistSafe, SelectedSite);
    DOREPLIFETIME(AGlistSafe, bPictureOpen);
    DOREPLIFETIME(AGlistSafe, bDoorOpen);
    DOREPLIFETIME(AGlistSafe, bReleased);
    DOREPLIFETIME(AGlistSafe, bDrawerOpen);
    DOREPLIFETIME(AGlistSafe, DialMark);
    DOREPLIFETIME(AGlistSafe, bDialReady);
    DOREPLIFETIME(AGlistSafe, KeypadStatus);
}
