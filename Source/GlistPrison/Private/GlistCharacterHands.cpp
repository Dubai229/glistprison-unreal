#include "GlistCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float GestureDuration = .44f;
}

void AGlistCharacter::CreateFirstPersonInteractionHand()
{
    FirstPersonCamera->SetEnableFirstPersonScale(true);
    FirstPersonCamera->SetFirstPersonScale(.65f);

    auto MakeViewArm = [this](const FName Name)
    {
        auto* Arm = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Arm->SetupAttachment(FirstPersonCamera);
        Arm->SetCollisionProfileName(TEXT("NoCollision"));
        Arm->SetGenerateOverlapEvents(false);
        Arm->SetOnlyOwnerSee(true);
        Arm->SetCastShadow(false);
        Arm->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Arm->SetVisibility(false);
        return Arm;
    };
    FirstPersonInteractionHand = MakeViewArm(TEXT("RightForearmView"));
    Inmate1101LeftStrikeArm = MakeViewArm(TEXT("Inmate1101LeftStrikeArm"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Inmate(
        TEXT("/Game/Prison/Characters/FirstPersonInteractions/Forearms/Inmate_RightForearm"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mischief(
        TEXT("/Game/Prison/Characters/FirstPersonInteractions/Forearms/Mischief_RightForearm"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Inmate1101(
        TEXT("/Game/Prison/Characters/Inmate1101/FirstPerson/Inmate1101_RightForearm/Inmate1101_RightForearm"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Inmate1101Left(
        TEXT("/Game/Prison/Characters/Inmate1101/FirstPerson/Inmate1101_LeftForearm/Inmate1101_LeftForearm"));
    InmateInteractionHandMesh = Inmate.Object;
    MischiefInteractionHandMesh = Mischief.Object;
    Inmate1101InteractionHandMesh = Inmate1101.Object;
    Inmate1101LeftStrikeArm->SetStaticMesh(Inmate1101Left.Object);
}

void AGlistCharacter::RefreshFirstPersonInteractionHand()
{
    UStaticMesh* Hands[] = {InmateInteractionHandMesh, MischiefInteractionHandMesh, Inmate1101InteractionHandMesh};
    FirstPersonInteractionHand->SetStaticMesh(CharacterVariant < UE_ARRAY_COUNT(Hands) ? Hands[CharacterVariant] : nullptr);
    FirstPersonInteractionHand->SetMaterial(0, GetMesh()->GetMaterial(0));
    if (CharacterVariant == 2) Inmate1101LeftStrikeArm->SetMaterial(0, GetMesh()->GetMaterial(0));
}

void AGlistCharacter::PlayInteractionGesture(const FVector& Target)
{
    InteractionTarget = Target;
    InteractionGestureTime = 0.f;
}

void AGlistCharacter::MulticastInteractionGesture_Implementation(FVector_NetQuantize Target)
{
    PlayInteractionGesture(Target);
}

float AGlistCharacter::GetInteractionReach() const
{
    if (PullUpBar || IsSleeping()) return 0.f;
    return FMath::SmoothStep(0.f, .14f, InteractionGestureTime)
        * (1.f - FMath::SmoothStep(.18f, GestureDuration, InteractionGestureTime));
}

void AGlistCharacter::UpdateInteractionGesture(float DeltaSeconds)
{
    InteractionGestureTime = FMath::Min(GestureDuration, InteractionGestureTime + DeltaSeconds);
    if (UpdateInmate1101StrikeView()) return;
    const float Reach = GetInteractionReach();
    const bool bVisible = IsLocallyControlled() && bFirstPerson && Reach > UE_KINDA_SMALL_NUMBER
        && FirstPersonInteractionHand->GetStaticMesh();
    FirstPersonInteractionHand->SetVisibility(bVisible);
    if (!bVisible) return;

    const FVector Offset = FirstPersonCamera->GetComponentTransform().InverseTransformPosition(InteractionTarget);
    const float Side = FMath::Clamp(Offset.Y / FMath::Max(Offset.X, 30.0), -.6, .6);
    const float Height = FMath::Clamp(Offset.Z / FMath::Max(Offset.X, 30.0), -.45, .45);
    FirstPersonInteractionHand->SetRelativeLocation(
        FVector(3 + 15 * Reach, 24 + (Side * 17 - 8) * Reach, -49 + (24 + Height * 16) * Reach));
    const FRotator Aim(10 + (12 + Height * 18) * Reach, -8 + (Side * 22 - 7) * Reach, 6);
    FirstPersonInteractionHand->SetRelativeRotation(Aim.Quaternion() * FRotator(0, 90, 0).Quaternion());
}

bool AGlistCharacter::UpdateInmate1101StrikeView()
{
    const bool bVisible = IsLocallyControlled() && bFirstPerson && IsInmate1101StrikePlaying();
    Inmate1101LeftStrikeArm->SetVisibility(bVisible && Inmate1101LeftStrikeArm->GetStaticMesh());
    if (!bVisible) return false;

    FirstPersonInteractionHand->SetVisibility(FirstPersonInteractionHand->GetStaticMesh() != nullptr);
    const FTransform Camera = FirstPersonCamera->GetComponentTransform();
    const USkeletalMeshComponent* Body = GetMesh();
    auto PoseArm = [&](UStaticMeshComponent* Arm, FName Shoulder, FName Elbow, FName Hand, double Side)
    {
        const FVector Wrist = Body->GetSocketLocation(Hand);
        const FVector Reach = Camera.InverseTransformVectorNoScale(Wrist - Body->GetSocketLocation(Shoulder));
        const FRotator Aim = Camera.InverseTransformVectorNoScale(Wrist - Body->GetSocketLocation(Elbow)).Rotation();
        Arm->SetRelativeLocation(FVector(
            30.0 + FMath::Clamp(Reach.X * .20, -8.0, 12.0),
            Side * 18.0 + FMath::Clamp(Reach.Y * .28, -11.0, 11.0),
            -29.0 + FMath::Clamp(Reach.Z * .35, -15.0, 14.0)));
        const FRotator ForegroundAim(FMath::Clamp(Aim.Pitch, -32.0, 32.0), FMath::Clamp(Aim.Yaw, -55.0, 55.0), 0);
        Arm->SetRelativeRotation(ForegroundAim.Quaternion() * FRotator(0, 90, 0).Quaternion());
    };
    PoseArm(FirstPersonInteractionHand, TEXT("mixamorig_RightArm"), TEXT("mixamorig_RightForeArm"), TEXT("mixamorig_RightHand"), 1.0);
    PoseArm(Inmate1101LeftStrikeArm, TEXT("mixamorig_LeftArm"), TEXT("mixamorig_LeftForeArm"), TEXT("mixamorig_LeftHand"), -1.0);
    return true;
}
