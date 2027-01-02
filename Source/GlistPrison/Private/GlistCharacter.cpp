#include "GlistCharacter.h"
#include "GlistGameplaySettings.h"
#include "Camera/PlayerCameraManager.h"
#include "GlistMovementComponent.h"
#include "GlistLaundryWater.h"
#include "GlistAnimInstance.h"
#include "GlistCrouchTestProbe.h"
#include "GlistCellDoorControl.h"
#include "DayNightCycleManager.h"
#include "GlistRoomDoor.h"
#include "GlistCodeGate.h"
#include "GlistSafe.h"
#include "GlistPullUpBar.h"
#include "GlistBenchPress.h"
#include "GlistBilliards.h"
#include "GlistPropGameplay.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Animation/BlendSpace1D.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "TimerManager.h"

AGlistCharacter::AGlistCharacter(const FObjectInitializer& Init)
    : Super(Init.SetDefaultSubobjectClass<UGlistMovementComponent>(CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PauseMat(TEXT("/Game/Prison/UI/M_PauseReferenceGraphics"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> PauseTex(TEXT("/Game/Prison/UI/T_PauseMenuReference"));
    PauseArtworkMaterial=PauseMat.Object;PauseArtworkTexture=PauseTex.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> SettingsTex(TEXT("/Game/Prison/UI/T_SettingsMenuReference"));
    SettingsArtworkTexture=SettingsTex.Object;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(45.f);
    SetMinNetUpdateFrequency(15.f);
    GetCapsuleComponent()->InitCapsuleSize(34.f,90.f);
    bUseControllerRotationYaw = false;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;
    BaseEyeHeight = 66.f;
    CrouchedEyeHeight=32.f;
    GetMesh()->SetRelativeLocation(FVector(0,0,-90));
    GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    GetMesh()->SetCollisionProfileName(TEXT("NoCollision"));
    GetMesh()->SetOwnerNoSee(true);
    GetMesh()->bCastHiddenShadow = true;
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0,0,66));
    FirstPersonCamera->bUsePawnControlRotation = true;
    FirstPersonCamera->FieldOfView = 90.f;
    CreateFirstPersonInteractionHand();
    CreateFirstPersonFeet();
    SleepAnimationAssets = {
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/FirstPersonInteractions/Inmate/InmateSleep.InmateSleep"))),
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/FirstPersonInteractions/Mischief/InmateSleep.InmateSleep"))),
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/Inmate1101/Source/Inmate1101Sleep_Normally.Inmate1101Sleep_Normally")))
    };
    SeatAnimationAssets = {
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/Seating/A_Inmate_Seated.A_Inmate_Seated"))),
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/Seating/A_Mischief_Seated.A_Mischief_Seated"))),
        TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(TEXT("/Game/Prison/Characters/Seating/A_Inmate1101_Seated.A_Inmate1101_Seated")))
    };
    ThirdPersonBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("ThirdPersonBoom"));
    ThirdPersonBoom->SetupAttachment(GetCapsuleComponent());
    ThirdPersonBoom->SetRelativeLocation(FVector(0,0,55));
    ThirdPersonBoom->TargetArmLength = 300.f;
    ThirdPersonBoom->bUsePawnControlRotation = true;
    ThirdPersonBoom->bDoCollisionTest = true;
    ThirdPersonBoom->ProbeSize = 12.f;
    ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
    ThirdPersonCamera->SetupAttachment(ThirdPersonBoom, USpringArmComponent::SocketName);
    ThirdPersonCamera->bUsePawnControlRotation = false;
    ThirdPersonCamera->bAutoActivate = false;
    ThirdPersonCamera->FieldOfView = 85.f;
    for(int32 I=1;I<=4;++I)
    {
        const FString WalkPath=FString::Printf(TEXT("/Game/Prison/Audio/Footsteps/S_Footstep_SoftWalk_%02d"),I);
        const FString RunPath=FString::Printf(TEXT("/Game/Prison/Audio/Footsteps/S_Footstep_SoftRun_%02d"),I);
        ConstructorHelpers::FObjectFinder<USoundBase> Walk(*WalkPath),Run(*RunPath);
        if(Walk.Succeeded())WalkFootsteps.Add(Walk.Object);
        if(Run.Succeeded())RunFootsteps.Add(Run.Object);
    }
    FootstepAttenuation=CreateDefaultSubobject<USoundAttenuation>(TEXT("FootstepAttenuation"));
    auto& Attenuation=FootstepAttenuation->Attenuation;
    Attenuation.bAttenuate=true;
    Attenuation.bSpatialize=true;
    Attenuation.AttenuationShapeExtents=FVector(90.f);
    Attenuation.FalloffDistance=650.f;
    Attenuation.bEnableOcclusion=true;
    Attenuation.OcclusionVolumeAttenuation=.25f;
    Attenuation.OcclusionLowPassFilterFrequency=1200.f;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> FemaleMesh(TEXT("/Game/Prison/Characters/Mischief/Source/Mischief_Walks/SkeletalMeshes/Mischief_Walks"));
    ReplacementFemaleMesh=FemaleMesh.Object;
    ReplacementFemaleAnimClassAsset=FSoftObjectPath(TEXT("/Game/Prison/Characters/Mischief/LocomotionV2/ABP_Inmate_Advanced.ABP_Inmate_Advanced_C"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Inmate1101(TEXT("/Game/Prison/Characters/Inmate1101/Source/Inmate1101.Inmate1101"));
    Inmate1101Mesh = Inmate1101.Object;
    Inmate1101AnimClassAsset = FSoftObjectPath(TEXT("/Game/Prison/Characters/Inmate1101/Locomotion/ABP_Inmate_Advanced.ABP_Inmate_Advanced_C"));
    Inmate1101SingleStrike = FSoftObjectPath(TEXT("/Game/Prison/Characters/Inmate1101/Actions/Inmate1101ActionsSingleStrike.Inmate1101ActionsSingleStrike"));
    Inmate1101DoubleStrike = FSoftObjectPath(TEXT("/Game/Prison/Characters/Inmate1101/Actions/Inmate1101ActionsDoubleStrike.Inmate1101ActionsDoubleStrike"));
}
void AGlistCharacter::BeginPlay()
{
    Super::BeginPlay();
    if(HasAuthority()&&!TActorIterator<AGlistPropGameplay>(GetWorld()))GetWorld()->SpawnActor<AGlistPropGameplay>();
    LoadSleepAnimations();
    if(HasAuthority()){MaxHealth=FMath::Max(1.f,MaxHealth);Health=MaxHealth;}
    if(HasAuthority()){MaxStamina=FMath::Max(1.f,MaxStamina);Stamina=MaxStamina;}
    const float PreviousHalfHeight=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Use the authored class scale so clients cannot apply the increase twice on replicated spawns.
    SetActorScale3D(GetClass()->GetDefaultObject<AGlistCharacter>()->GetActorScale3D()*1.09f);
    if(HasAuthority())SetActorLocation(GetActorLocation()+FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-PreviousHalfHeight),false,nullptr,ETeleportType::TeleportPhysics);
    CastChecked<UGlistMovementComponent>(GetCharacterMovement())->SettleInitialFloor();
    StandingCameraZ=FirstPersonCamera->GetRelativeLocation().Z;StandingBoomZ=ThirdPersonBoom->GetRelativeLocation().Z;
    // Older pawn Blueprints retain their previous Dora property; skin 2 now uses the replacement.
    ReplacementFemaleAnimClass=ReplacementFemaleAnimClassAsset.LoadSynchronous();
    if(ReplacementFemaleMesh)DoraMesh=ReplacementFemaleMesh;
    Inmate1101AnimClass = Inmate1101AnimClassAsset.LoadSynchronous();
    bFirstPerson = true;
    FirstPersonCamera->SetActive(true);
    ThirdPersonCamera->SetActive(false);
    GetMesh()->SetOwnerNoSee(true);
    TurnTarget = GetActorRotation().Yaw;
    PreviousFootstepLocation=GetActorLocation();
    OriginalCharacterMesh=GetMesh()->GetSkeletalMeshAsset();
    OriginalCharacterAnimClass=GetMesh()->GetAnimClass();
    OriginalCharacterTransform=GetMesh()->GetRelativeTransform();
    for(auto* Material:GetMesh()->GetMaterials())OriginalCharacterMaterials.Add(Material);
    bAppearanceReady=true;
    if(CharacterVariant!=0)OnRep_CharacterVariant();
    RefreshFirstPersonInteractionHand();
    ApplyLocalGameplaySettings();
    GetMesh()->TickAnimation(1.f/60.f,false);GetMesh()->RefreshBoneTransforms();
#if !UE_BUILD_SHIPPING
    const bool bTestPullUp = FParse::Param(FCommandLine::Get(), TEXT("GlistPullUpTest"));
    if (bTestPullUp && GetNetMode() == NM_DedicatedServer)
    {
        TActorIterator<AGlistPullUpBar> Bar(GetWorld());
        if (Bar)
        {
            SetActorLocation(Bar->GetUseLocation() + Bar->GetActorForwardVector() * 110.f + FVector(0, 0, 25),
                false, nullptr, ETeleportType::TeleportPhysics);
            CastChecked<UGlistMovementComponent>(GetCharacterMovement())->SettleInitialFloor();
        }
    }
    const bool bBenchTest = FParse::Param(FCommandLine::Get(), TEXT("GlistBenchPressTest"));
    if (FParse::Param(FCommandLine::Get(), TEXT("GlistSpawnOnly")) || ((bTestPullUp || bBenchTest) && GetNetMode() == NM_Standalone))
        GetWorld()->SpawnActor<AGlistCrouchTestProbe>();
#endif
}
void AGlistCharacter::CrouchPressed(){if(!PullUpBar&&!IsSleeping()&&!IsSeated()&&!IsPauseMenuOpen()&&!IsGateKeypadOpen()){RequestSprint(false);Crouch();}}
void AGlistCharacter::CrouchReleased(){UnCrouch();}
void AGlistCharacter::OnStartCrouch(float Adjust,float Scaled)
{
    Super::OnStartCrouch(Adjust,Scaled);
    if(FirstPersonCamera)FirstPersonCamera->AddRelativeLocation(FVector(0,0,Adjust));
    if(ThirdPersonBoom)ThirdPersonBoom->AddRelativeLocation(FVector(0,0,Adjust));
}
void AGlistCharacter::OnEndCrouch(float Adjust,float Scaled)
{
    Super::OnEndCrouch(Adjust,Scaled);
    if(FirstPersonCamera)FirstPersonCamera->AddRelativeLocation(FVector(0,0,-Adjust));
    if(ThirdPersonBoom)ThirdPersonBoom->AddRelativeLocation(FVector(0,0,-Adjust));
}
void AGlistCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();ApplyLocalGameplaySettings();
#if !UE_BUILD_SHIPPING
    if (GetNetMode() == NM_Client && FParse::Param(FCommandLine::Get(), TEXT("GlistPullUpTest"))
        && !TActorIterator<AGlistCrouchTestProbe>(GetWorld()))
        GetWorld()->SpawnActor<AGlistCrouchTestProbe>();
#endif
}
void AGlistCharacter::ApplyLocalGameplaySettings()
{
    if(!IsLocallyControlled())return;
    const auto* Settings=UGlistGameplaySettings::Get();
    FirstPersonCamera->SetFieldOfView(Settings->FieldOfView);
    ThirdPersonCamera->SetFieldOfView(Settings->FieldOfView);
    UGameplayStatics::SetSubtitlesEnabled(Settings->bSubtitles);
    UGlistGameplaySettings::Get()->ApplyAudio(this);
    if(!Settings->bCameraShake)if(auto* PC=Cast<APlayerController>(Controller))
        if(PC->PlayerCameraManager)PC->PlayerCameraManager->StopAllCameraShakes(true);
}
void AGlistCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis(TEXT("GlistForward"),this,&AGlistCharacter::MoveForward);
    Input->BindAxis(TEXT("GlistRight"),this,&AGlistCharacter::MoveRight);
    Input->BindAxis(TEXT("GlistYaw"),this,&AGlistCharacter::LookYaw);
    Input->BindAxis(TEXT("GlistPitch"),this,&AGlistCharacter::LookPitch);
    Input->BindAction(TEXT("GlistSprint"),IE_Pressed,this,&AGlistCharacter::SprintPressed);
    Input->BindAction(TEXT("GlistSprint"),IE_Released,this,&AGlistCharacter::SprintReleased);
    Input->BindAction(TEXT("GlistView"),IE_Pressed,this,&AGlistCharacter::ToggleView);
    Input->BindAction(TEXT("GlistPause"),IE_Pressed,this,&AGlistCharacter::TogglePauseMenu);
    Input->BindAction(TEXT("GlistInteract"),IE_Pressed,this,&AGlistCharacter::Interact);
    Input->BindAction(TEXT("GlistJump"),IE_Pressed,this,&AGlistCharacter::JumpOrPullUp);
    Input->BindAction(TEXT("GlistJump"),IE_Released,this,&ACharacter::StopJumping);
    Input->BindAction(TEXT("GlistCrouch"),IE_Pressed,this,&AGlistCharacter::CrouchPressed);
    Input->BindAction(TEXT("GlistCrouch"),IE_Released,this,&AGlistCharacter::CrouchReleased);
    Input->BindKey(EKeys::One,IE_Pressed,this,&AGlistCharacter::SelectOriginalCharacter);
    Input->BindKey(EKeys::Two,IE_Pressed,this,&AGlistCharacter::SelectDoraCharacter);
    Input->BindKey(EKeys::Three,IE_Pressed,this,&AGlistCharacter::SelectInmate1101);
    Input->BindKey(EKeys::NumPadOne,IE_Pressed,this,&AGlistCharacter::SelectOriginalCharacter);
    Input->BindKey(EKeys::NumPadTwo,IE_Pressed,this,&AGlistCharacter::SelectDoraCharacter);
    Input->BindKey(EKeys::NumPadThree,IE_Pressed,this,&AGlistCharacter::SelectInmate1101);
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AGlistCharacter::Inmate1101StrikePressed).bConsumeInput = false;
}
bool AGlistCharacter::HasCharacterAppearance(uint8 Variant) const
{
    switch (Variant)
    {
    case 0: return true;
    case 1: return DoraMesh && ReplacementFemaleAnimClass;
    case 2: return Inmate1101Mesh && Inmate1101AnimClass;
    default: return false;
    }
}
void AGlistCharacter::SelectCharacter(uint8 Variant)
{
    if(!HasCharacterAppearance(Variant)||PullUpBar||IsSleeping()||IsSeated()||IsGateKeypadOpen()||!IsLocallyControlled())return;
    ServerSelectCharacter(Variant);
}
void AGlistCharacter::ServerSelectCharacter_Implementation(uint8 Variant)
{
    if(!HasCharacterAppearance(Variant)||Variant==CharacterVariant||PullUpBar||IsSleeping()||IsSeated())return;
    CharacterVariant=Variant;OnRep_CharacterVariant();ForceNetUpdate();
}
void AGlistCharacter::OnRep_CharacterVariant()
{
    if(!bAppearanceReady||!OriginalCharacterMesh)return;
    if(!HasCharacterAppearance(CharacterVariant))return;
    GetWorldTimerManager().ClearTimer(Inmate1101StrikeClickTimer);
    Inmate1101StrikeMontage = nullptr;
    auto* BodyMesh=GetMesh();
    BodyMesh->EmptyOverrideMaterials();
    if(CharacterVariant!=0)
    {
        USkeletalMesh* SelectedMesh = CharacterVariant == 1 ? DoraMesh.Get() : Inmate1101Mesh.Get();
        BodyMesh->SetSkeletalMesh(SelectedMesh);
        const auto Bounds=SelectedMesh->GetBounds();
        const float Height=Bounds.BoxExtent.Z*2.f;
        const float Scale=(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()*2.f-6.f)/FMath::Max(Height,1.f);
        BodyMesh->SetRelativeRotation(FRotator(0,OriginalCharacterTransform.Rotator().Yaw,0));
        BodyMesh->SetRelativeScale3D(FVector(Scale));
        const float BaseZ=-GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Scale;
        BodyMesh->SetRelativeLocation(FVector(0,0,BaseZ));
        BodyMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        BodyMesh->SetAnimInstanceClass(CharacterVariant == 1 ? ReplacementFemaleAnimClass : Inmate1101AnimClass);
    }
    else
    {
        BodyMesh->SetSkeletalMesh(OriginalCharacterMesh);
        BodyMesh->SetRelativeTransform(OriginalCharacterTransform);
        for(int32 I=0;I<OriginalCharacterMaterials.Num();++I)BodyMesh->SetMaterial(I,OriginalCharacterMaterials[I]);
        BodyMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        BodyMesh->SetAnimInstanceClass(OriginalCharacterAnimClass);
    }
    BodyMesh->SetOwnerNoSee(bFirstPerson);
    RefreshFirstPersonInteractionHand();
}
void AGlistCharacter::MoveForward(float Value)
{
    if (!PullUpBar && !IsSleeping() && !IsSeated() && Controller && !FMath::IsNearlyZero(Value)) AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::X),Value);
}
void AGlistCharacter::MoveRight(float Value)
{
    if (!PullUpBar && !IsSleeping() && !IsSeated() && Controller && !FMath::IsNearlyZero(Value)) AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),Value);
}
void AGlistCharacter::RequestSprint(bool bSprint) { CastChecked<UGlistMovementComponent>(GetCharacterMovement())->bSprintRequested = bSprint; }
void AGlistCharacter::SprintPressed() { if (!PullUpBar && !IsSleeping() && !IsSeated()) RequestSprint(true); }
void AGlistCharacter::SprintReleased() { RequestSprint(false); }
void AGlistCharacter::Interact()
{
    if(!IsLocallyControlled()) return;
    if(IsGateKeypadOpen()||IsPauseMenuOpen())return;
    const FRotator View = Controller ? Controller->GetControlRotation() : GetActorRotation();
    if (IsSeated())
    {
        ServerInteract(SeatedFurniture, View);
        return;
    }
    for(TActorIterator<AGlistBilliards> It(GetWorld());It;++It)
    {
        if(It->IsPlaying()){It->Leave();return;}
        if(It->CanPlay(this)){It->Play(this);return;}
    }
    if (IsSleeping())
    {
        ServerInteract(SleepingBed, View);
        return;
    }
    if (PullUpBar)
    {
        ServerInteract(PullUpBar, View);
        return;
    }
    for(TActorIterator<AGlistCodeGate> It(GetWorld());It;++It)
        if(It->CanUse(this,true)){OpenGateKeypad(*It);return;}
    FHitResult SafeHit;
    if (auto* Safe = AGlistSafe::FindInView(*this, View, SafeHit); Safe && Safe->GetPrompt(SafeHit))
    {
        if (Safe->IsDial(SafeHit)) OpenSafeDial(*Safe);
        else if (Safe->IsKeypad(SafeHit)) OpenWallSafeKeypad(*Safe);
        else ServerInteract(Safe, View);
        return;
    }
    AGlistPullUpBar* Bar = FindPullUpBar();
    AActor* Best = Bar;
    float Distance = Bar ? FVector::DistSquared(GetActorLocation(), Bar->GetUseLocation()) : MAX_flt;
    for(TActorIterator<AGlistCellDoorControl> It(GetWorld());It;++It)
    {
        const float D=FVector::DistSquared(GetActorLocation(),It->GetInteractionLocation());
        if(D<Distance&&It->CanInteract(this)) { Best=*It; Distance=D; }
    }
    for(TActorIterator<AGlistRoomDoor> It(GetWorld());It;++It)
    {
        const float D=FVector::DistSquared(GetActorLocation(),It->GetInteractionLocation());
        if(D<Distance&&It->CanInteract(this)) { Best=*It; Distance=D; }
    }
    double BedDistance = 0;
    if (auto* Bed = FindSleepingBed(&BedDistance); Bed && BedDistance < Distance)
    {
        Best = Bed;
        Distance = BedDistance;
    }
    FVector SeatAnchor;
    double SeatDistance;
    if (auto* Seat = FindSeat(SeatAnchor, SeatDistance); Seat && SeatDistance < Distance) Best = Seat;
    if (Best) ServerInteract(Best, View);
}
void AGlistCharacter::ServerInteract_Implementation(AActor* Target,FRotator InteractionView)
{
    if(!IsValid(Target)||Target->GetWorld()!=GetWorld()||InteractionView.ContainsNaN())return;
    if (IsSeated())
    {
        if (Target == SeatedFurniture) LeaveSeat();
        return;
    }
    if (IsSleeping())
    {
        if (Target == SleepingBed) LeaveBed();
        return;
    }
    if (PullUpBar)
    {
        if (Target == PullUpBar) PullUpBar->Release(*this);
        return;
    }
    if (auto* Safe = Cast<AGlistSafe>(Target))
    {
        FHitResult Hit;
        if (AGlistSafe::FindInView(*this, InteractionView, Hit) == Safe && Safe->Use(*this, Hit))
            MulticastInteractionGesture(Hit.ImpactPoint);
        return;
    }
    if (auto* Bar = Cast<AGlistPullUpBar>(Target))
    {
        Bar->TryMount(*this, InteractionView);
        return;
    }
    if (auto* Furniture = Cast<AStaticMeshActor>(Target))
    {
        if (!TrySit(*Furniture, InteractionView)) LieOnBed(*Furniture);
    }
    else if (auto* Control = Cast<AGlistCellDoorControl>(Target))
    {
        if (Control->TryToggle(this)) MulticastInteractionGesture(Control->GetInteractionLocation());
    }
    else if (auto* Door = Cast<AGlistRoomDoor>(Target))
    {
        if (Door->TryToggle(this, &InteractionView))
        {
            const FVector Eye = GetPawnViewLocation();
            FHitResult Hit;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(GlistDoorGesture), true, this);
            const bool bHitDoor = GetWorld()->LineTraceSingleByChannel(
                Hit, Eye, Eye + InteractionView.Vector() * 260.f, ECC_Visibility, Query) && Hit.GetActor() == Door;
            MulticastInteractionGesture(bHitDoor ? Hit.ImpactPoint : Door->GetInteractionLocation());
        }
    }

}
void AGlistCharacter::ToggleView()
{
    if (!IsLocallyControlled() || PullUpBar || IsSleeping()) return;
    bFirstPerson = !bFirstPerson;
    FirstPersonCamera->SetActive(bFirstPerson);
    ThirdPersonCamera->SetActive(!bFirstPerson);
    GetMesh()->SetOwnerNoSee(bFirstPerson);
}
FRotator AGlistCharacter::GetLookRotation() const
{
    // Keep orbit look independent from character aim until head tracking is requested.
    if (!bFirstPerson) return GetActorRotation();
    return IsLocallyControlled() && Controller ? Controller->GetControlRotation() : ReplicatedLookRotation;
}
void AGlistCharacter::UpdateBodyFacing(float Dt)
{
    if (PullUpBar || GetCharacterMovement()->MovementMode == MOVE_None ||
        GetLocalRole() == ROLE_SimulatedProxy || Dt <= 0.f) return;
    const FRotator Look=Controller ? Controller->GetControlRotation() : ReplicatedLookRotation;
    const float Yaw = GetActorRotation().Yaw;
    const float Delta = FMath::FindDeltaAngleDegrees(Yaw,Look.Yaw);
    const bool bMoving = GetVelocity().SizeSquared2D() > 25.f || !GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero();
    const bool bOrbitFacing = IsLocallyControlled() && !bClientUpdating
        ? !bFirstPerson : CastChecked<UGlistMovementComponent>(GetCharacterMovement())->bThirdPersonFacing;
    if (bOrbitFacing)
    {
        bBodyTurning = false;
        TurnDirection = 0.f;
        // Face real momentum while moving; looking at the new input immediately makes reversals skate sideways.
        const FVector Intent = GetVelocity().SizeSquared2D()>FMath::Square(60.f)
            ? GetVelocity() : GetCharacterMovement()->GetCurrentAcceleration();
        if (bMoving && !Intent.IsNearlyZero())
            SetActorRotation(FRotator(0,FMath::FixedTurn(Yaw,Intent.Rotation().Yaw,Dt*420.f),0));
        TurnTarget = GetActorRotation().Yaw;
        return;
    }
    float NewYaw = Yaw;
    if (bMoving)
    {
        bBodyTurning = false;
        NewYaw = FMath::RInterpTo(FRotator(0,Yaw,0),FRotator(0,Look.Yaw,0),Dt,10.f).Yaw;
    }
    else
    {
        if (!bBodyTurning && FMath::Abs(Delta) > TurnInPlaceThreshold)
        {
            bBodyTurning = true;
            TurnTarget = Look.Yaw;
            TurnDirection = FMath::Sign(Delta);
        }
        if (bBodyTurning)
        {
            NewYaw = FMath::FixedTurn(Yaw,TurnTarget,Dt*115.f);
            if (FMath::Abs(FMath::FindDeltaAngleDegrees(NewYaw,TurnTarget)) < 2.f) bBodyTurning = false;
        }
    }
    SetActorRotation(FRotator(0,NewYaw,0));
}
void AGlistCharacter::Tick(float Dt)
{
    PreImpactVelocity=GetVelocity();
    Super::Tick(Dt);
    UpdateSafeDialMode();
    UpdateInteractionGesture(Dt);
    UpdatePullUpInput(Dt);
    FVector Eye=FirstPersonCamera->GetRelativeLocation();
    // Keep the eye inside the blocking capsule, even when looking down against a thin grille.
    const FVector EyeForward=FVector::ZeroVector;
    Eye.X=FMath::FInterpTo(Eye.X,EyeForward.X,Dt,18.f);Eye.Y=FMath::FInterpTo(Eye.Y,EyeForward.Y,Dt,18.f);
    const float TargetEye = IsSeated() ? 26.f : (bIsCrouched ? CrouchedEyeHeight : StandingCameraZ);
    Eye.Z=FMath::FInterpTo(Eye.Z,TargetEye,Dt,12.f);FirstPersonCamera->SetRelativeLocation(Eye);
    if (const auto* Bench = Cast<AGlistBenchPress>(PullUpBar))
        ThirdPersonBoom->SetWorldLocation(Bench->GetPadLocation() + FVector(0, 0, 27));
    else if (!IsSleeping())
    {
        const FVector Target(0, 0, IsSeated() ? 24.f : (bIsCrouched ? StandingBoomZ - 20.f : StandingBoomZ));
        ThirdPersonBoom->SetRelativeLocation(FMath::VInterpTo(ThirdPersonBoom->GetRelativeLocation(), Target, Dt, 12.f));
    }
    UpdateDayNightDebugInput();
    UpdateStamina(Dt);
    UpdateFootsteps(Dt);
    const float BaseFOV=UGlistGameplaySettings::Get()->FieldOfView;
    const float EffortZoom=PullUpBar?FMath::SmoothStep(0.f,1.f,PullUpBar->GetProgress())*2.5f:0.f;
    ThirdPersonCamera->SetFieldOfView(FMath::FInterpTo(ThirdPersonCamera->FieldOfView,BaseFOV-EffortZoom,Dt,7.f));
    RefreshFirstPersonBody();
    if (HasAuthority() && Controller)
    {
        ReplicatedLookRotation = Controller->GetControlRotation();
    }
}
void AGlistCharacter::UpdateStamina(float Dt)
{
    if(!HasAuthority()||Dt<=0)return;
    const auto* Move=CastChecked<UGlistMovementComponent>(GetCharacterMovement());
    const float Speed=GetVelocity().Size2D();
    // Spend only on actual grounded sprint travel; holding Shift or pushing a wall costs nothing.
    const bool Running=CanSprint()&&Move->bSprintRequested&&!bIsCrouched&&Move->IsMovingOnGround()&&Speed>Move->GetWalkSpeed()+10.f;
    if(Running)Stamina=FMath::Max(0.f,Stamina-StaminaDrainPerSecond*Dt);
    else if(Move->IsMovingOnGround())
    {
        const float Recovery=Speed<10.f?1.f:Speed<=Move->GetWalkSpeed()+5.f?.7f:0.f;
        Stamina=FMath::Min(MaxStamina,Stamina+StaminaRestorePerSecond*Recovery*Dt);
    }
    const bool WasExhausted=bStaminaExhausted;
    if(Stamina<=0)bStaminaExhausted=true;
    else if(Stamina>=MaxStamina*.25f)bStaminaExhausted=false;
    if(WasExhausted!=bStaminaExhausted)ForceNetUpdate();
}
void AGlistCharacter::UpdateDayNightDebugInput()
{
#if !UE_BUILD_SHIPPING
    if(!IsLocallyControlled())return;
    const auto* PC=Cast<APlayerController>(Controller);
    const bool bHeld=PC&&!IsPauseMenuOpen()&&!IsGateKeypadOpen()&&PC->IsInputKeyDown(EKeys::L);
    if(bHeld!=bDayNightDebugHeld){bDayNightDebugHeld=bHeld;ServerSetDayNightDebugAcceleration(bHeld);}
#endif
}
void AGlistCharacter::ServerSetDayNightDebugAcceleration_Implementation(bool bHeld)
{
#if !UE_BUILD_SHIPPING
    auto* PC=Cast<APlayerController>(Controller);
    for(TActorIterator<ADayNightCycleManager> It(GetWorld());It;++It){It->RequestDebugAcceleration(PC,bHeld);break;}
#endif
}
void AGlistCharacter::UpdateFootsteps(float Dt)
{
    const FVector Position=GetActorLocation();
    const float Distance=FVector::Dist2D(Position,PreviousFootstepLocation);
    PreviousFootstepLocation=Position;
    if(GetNetMode()==NM_DedicatedServer||Dt<=0)return;
    const auto* Move=GetCharacterMovement();
    const float Speed=GetVelocity().Size2D();
    const bool Standing=Move->IsMovingOnGround()&&Speed<25.f;
    if(Standing&&!bWaterStanding)
    {
        AGlistLaundryWater::ReactToFootstep(this,false,0);
        AGlistLaundryWater::ReactToFootstep(this,false,1);
    }
    bWaterStanding=Standing;
    // Measure real travel: pushing a wall, standing still and falling make no steps.
    // Ignore teleports/network corrections instead of emitting a burst of footsteps.
    if(!Move->IsMovingOnGround()||Speed<25.f||Distance<.01f||Distance>FMath::Max(100.f,Speed*Dt*3.f+30.f))
    {
        FootstepDistance=0;bFootstepMoving=false;bFootContact[0]=bFootContact[1]=true;return;
    }
    const auto* GlistMove=CastChecked<UGlistMovementComponent>(Move);
    const bool Running=!bIsCrouched&&Speed>(GlistMove->GetWalkSpeed()+GlistMove->GetSprintSpeed())*.5f;
    const float Stride=Running?148.f:108.f;
    int32 ContactFoot=0;
    if(!bFootstepMoving){FootstepDistance=Stride*.45f;bFootstepMoving=true;}
    if(auto* Anim=Cast<UGlistAnimInstance>(GetMesh()->GetAnimInstance()))
    {
        bool Contact=false;
        const FName Curves[]={TEXT("FootPlant_L"),TEXT("FootPlant_R")};
        for(int32 I=0;I<2;++I)
        {
            const float Plant=Anim->GetCurveValue(Curves[I]);
            if(Plant<.25f)bFootContact[I]=false;
            else if(Plant>.7f&&!bFootContact[I]){bFootContact[I]=true;Contact=true;ContactFoot=I;}
        }
        if(!Contact)return;
    }
    else
    {
        // Fall back to travelled distance when no locomotion instance provides contact curves.
        FootstepDistance+=Distance;
        if(FootstepDistance<Stride)return;
        FootstepDistance=FMath::Fmod(FootstepDistance,Stride);
    }
    AGlistLaundryWater::ReactToFootstep(this,Running,ContactFoot);
    const auto& Sounds=Running?RunFootsteps:WalkFootsteps;
    if(Sounds.IsEmpty())return;
    int32& Last=Running?PreviousRunFootstep:PreviousWalkFootstep;
    int32 Index=FMath::RandRange(0,Sounds.Num()-1);
    if(Sounds.Num()>1&&Index==Last)Index=(Index+1+FMath::RandRange(0,Sounds.Num()-2))%Sounds.Num();
    Last=Index;
    const float Volume=FootstepVolume*(Running?1.12f:1.f)*FMath::FRandRange(.92f,1.f);
    const float Pitch=FMath::FRandRange(.975f,1.025f);
    if(IsLocallyControlled())UGameplayStatics::PlaySound2D(this,Sounds[Index],Volume,Pitch);
    else UGameplayStatics::PlaySoundAtLocation(this,Sounds[Index],Position-FVector(0,0,85),Volume,Pitch,0.f,FootstepAttenuation);
    if(FParse::Param(FCommandLine::Get(),TEXT("GlistFootstepTest")))
        UE_LOG(LogTemp,Display,TEXT("GLIST_FOOTSTEP mode=%s time=%.3f speed=%.1f variant=%d"),Running?TEXT("run"):TEXT("walk"),GetWorld()->GetTimeSeconds(),Speed,Index);
}
float AGlistCharacter::TakeDamage(float DamageAmount,const FDamageEvent& DamageEvent,AController* EventInstigator,AActor* DamageCauser)
{
    if(!HasAuthority()||!FMath::IsFinite(DamageAmount)||DamageAmount<=0.f||Health<=0.f)return 0.f;
    const float Applied=Super::TakeDamage(DamageAmount,DamageEvent,EventInstigator,DamageCauser);
    if(!FMath::IsFinite(Applied)||Applied<=0.f)return 0.f;
    const float Lost=FMath::Min(Health,Applied);
    Health-=Lost;
    ForceNetUpdate();
    return Lost;
}
void AGlistCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AGlistCharacter, ReplicatedLookRotation, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(AGlistCharacter, bFirstPerson, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(AGlistCharacter, bBodyTurning, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(AGlistCharacter, TurnDirection, COND_SkipOwner);
    DOREPLIFETIME(AGlistCharacter,CharacterVariant);
    DOREPLIFETIME_CONDITION(AGlistCharacter,PullUpMountPosition,COND_OwnerOnly);
    DOREPLIFETIME(AGlistCharacter,PullUpBar);
    DOREPLIFETIME(AGlistCharacter,SleepingBed);
    DOREPLIFETIME(AGlistCharacter,SeatedFurniture);
    DOREPLIFETIME(AGlistCharacter,OccupiedSeat);
    DOREPLIFETIME_CONDITION(AGlistCharacter,Stamina,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AGlistCharacter,Health,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AGlistCharacter,bStaminaExhausted,COND_OwnerOnly);
}
