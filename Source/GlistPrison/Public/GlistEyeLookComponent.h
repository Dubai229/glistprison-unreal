#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GlistEyeLookComponent.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMeshComponent;

/** Provides normalized gaze offsets for materials or an Animation Blueprint. */
UCLASS(ClassGroup=(Glist), meta=(BlueprintSpawnableComponent))
class GLISTPRISON_API UGlistEyeLookComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UGlistEyeLookComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION(BlueprintCallable, Category="Glist|Eyes")
    void BindEyeMaterial(USkeletalMeshComponent* Mesh, UMaterialInterface* MaterialOverride, int32 MaterialSlot = 0);

    UFUNCTION(BlueprintPure, Category="Glist|Eyes")
    FVector2D GetGaze() const { return CurrentGaze; }

    UPROPERTY(EditAnywhere, Category="Glist|Eyes", meta=(ClampMin="1"))
    float LookDistance = 340.f;

    UPROPERTY(EditAnywhere, Category="Glist|Eyes", meta=(ClampMin="1", ClampMax="90"))
    float MaxYaw = 30.f;

    UPROPERTY(EditAnywhere, Category="Glist|Eyes", meta=(ClampMin="1", ClampMax="90"))
    float MaxPitch = 20.f;

    UPROPERTY(EditAnywhere, Category="Glist|Eyes", meta=(ClampMin="0"))
    float StandingEyeHeight = 155.f;

private:
    FVector GetEyeOrigin() const;
    void FindGaze();

    UPROPERTY(Replicated)
    FVector2D TargetGaze = FVector2D::ZeroVector;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> EyeMaterial;

    FVector2D CurrentGaze = FVector2D::ZeroVector;
    TWeakObjectPtr<AActor> LastTarget;
    float TimeUntilSearch = 0.f;
};

UCLASS()
class GLISTPRISON_API AGlistEyeLookStandin : public AActor
{
    GENERATED_BODY()

public:
    AGlistEyeLookStandin();
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Glist|Eyes")
    TObjectPtr<USkeletalMeshComponent> Body;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Glist|Eyes")
    TObjectPtr<UGlistEyeLookComponent> EyeLook;

    UPROPERTY(EditAnywhere, Category="Glist|Eyes")
    TObjectPtr<UAnimSequence> IdleAnimation;

    UPROPERTY(EditAnywhere, Category="Glist|Eyes")
    TObjectPtr<UMaterialInterface> EyeMaterialOverride;
};
