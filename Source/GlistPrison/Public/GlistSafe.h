#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlistSafe.generated.h"

class ACharacter;
class AStaticMeshActor;
class UPointLightComponent;
class UStaticMeshComponent;

USTRUCT()
struct FGlistSafeSite
{
    GENERATED_BODY()

    UPROPERTY(EditInstanceOnly)
    FTransform Mount;

    UPROPERTY(EditInstanceOnly)
    TObjectPtr<AStaticMeshActor> Picture;

    UPROPERTY(EditInstanceOnly)
    TArray<TObjectPtr<AStaticMeshActor>> WallInfill;

    UPROPERTY(EditInstanceOnly)
    FVector PictureHinge = FVector::ZeroVector;

    UPROPERTY(EditInstanceOnly)
    float PictureSwing = 106.f;
};

UCLASS()
class GLISTPRISON_API AGlistSafe : public AActor
{
    GENERATED_BODY()

public:
    AGlistSafe();

    static AGlistSafe* FindInView(const ACharacter& User, const FRotator& View, FHitResult& Hit);
    const TCHAR* GetPrompt(const FHitResult& Hit) const;
    bool IsDial(const FHitResult& Hit) const;
    bool IsDialReady() const { return bDialReady; }
    bool GetDialView(const ACharacter& User, FVector& Location, FRotator& Rotation, float& Fov) const;
    bool CanTurnDial(const ACharacter& User) const;
    void TurnDial(ACharacter& User, int32 Direction);
    bool IsKeypad(const FHitResult& Hit) const;
    bool CanUseKeypad(const ACharacter& User) const;
    int32 GetKeypadCodeLength() const { return KeypadCode.Len(); }
    int32 SubmitKeypad(ACharacter& User, const FString& Code);
    bool Use(ACharacter& User, const FHitResult& Hit);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Liner;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Door;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Handle;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Dial;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Drawer;
    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> Bolts;
    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> Keys;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> KeypadLight;

    UPROPERTY(EditInstanceOnly)
    TArray<FGlistSafeSite> Sites;
    UPROPERTY(EditInstanceOnly)
    TArray<int32> DialCode = {90, 10, 90};
    UPROPERTY(EditInstanceOnly)
    FString KeypadCode = TEXT("4617");
    UPROPERTY(EditInstanceOnly)
    float DoorSwing = 103.f;

    UPROPERTY(ReplicatedUsing=OnRep_Site)
    int32 SelectedSite = INDEX_NONE;
    UPROPERTY(Replicated)
    bool bPictureOpen = false;
    UPROPERTY(Replicated)
    bool bDoorOpen = false;
    UPROPERTY(Replicated)
    bool bReleased = false;
    UPROPERTY(Replicated)
    bool bDrawerOpen = false;
    UPROPERTY(Replicated)
    int32 DialMark = 0;
    UPROPERTY(Replicated)
    bool bDialReady = false;
    UPROPERTY(Replicated)
    int32 KeypadStatus = 0;

    UFUNCTION()
    void OnRep_Site();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastDialClick(bool bCorrectMark);

    bool IsWallSafe() const { return !Sites.IsEmpty(); }
    bool HasRevealedDoor() const { return !IsWallSafe() || (SelectedSite != INDEX_NONE && AppliedPicture >= .99f); }
    bool IsDialCodeReady() const;
    void ResetCombination();

    FTransform ClosedPicture;
    TArray<FVector> BoltOrigins;
    FVector DrawerOrigin = FVector::ZeroVector;
    float AppliedPicture = 0.f;
    float AppliedDoor = 0.f;
    float AppliedHandle = 0.f;
    float AppliedDrawer = 0.f;
    float AppliedDial = 0.f;
    int32 AppliedSite = INDEX_NONE;
    int32 DisplayStatus = 0;
    int32 DialStep = 0;
    int32 DialDirection = 0;
    bool bDialMoved = false;
    double NextDialInput = 0.;
    TWeakObjectPtr<ACharacter> DialUser;
    FTimerHandle KeypadFeedback;

    struct FKeypadAttempt
    {
        int32 Failures = 0;
        double LockoutUntil = 0.;
    };
    TMap<TWeakObjectPtr<ACharacter>, FKeypadAttempt> KeypadAttempts;
};
