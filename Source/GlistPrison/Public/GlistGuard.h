#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GlistGuard.generated.h"
class UAnimSequence;
class USoundBase;
class USoundAttenuation;

UENUM(BlueprintType)
enum class EGuardAction : uint8 { Inspect, Cells, Door, Lift };
USTRUCT(BlueprintType)
struct FGuardPatrolStop
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FString Label;
    UPROPERTY(EditAnywhere) TArray<FVector> Path;
    UPROPERTY(EditAnywhere) TObjectPtr<AActor> Target;
    UPROPERTY(EditAnywhere) FVector LookAt=FVector::ZeroVector;
    UPROPERTY(EditAnywhere) EGuardAction Action=EGuardAction::Inspect;
    UPROPERTY(EditAnywhere) float WaitBefore=0.f;
    UPROPERTY(EditAnywhere) float WaitAfter=2.f;
};
UCLASS(Blueprintable)
class GLISTPRISON_API AGlistGuard : public ACharacter
{
    GENERATED_BODY()
public:
    AGlistGuard();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual float TakeDamage(float Damage,const FDamageEvent& Event,AController* Instigator,AActor* Causer) override;
    virtual bool ShouldTakeDamage(float Damage,const FDamageEvent& Event,AController* EventInstigator,AActor* Causer) const override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Guard") float MaxHealth=300.f;
    UPROPERTY(ReplicatedUsing=OnRep_Health,VisibleAnywhere,BlueprintReadOnly,Category="Guard") float Health=300.f;
    UPROPERTY(EditAnywhere,Category="Guard") float WalkSpeed=140.f;
    UPROPERTY(EditAnywhere,Category="Guard") float InitialDelay=2.f;
    UPROPERTY(EditInstanceOnly,Category="Patrol") TArray<FGuardPatrolStop> Patrol;
    UPROPERTY(EditAnywhere,Category="Patrol") int32 RepeatFrom=10;
    UPROPERTY(Replicated,VisibleAnywhere,BlueprintReadOnly,Category="Patrol") int32 StopIndex=0;
    UPROPERTY(Replicated,VisibleAnywhere,BlueprintReadOnly,Category="Patrol") bool bTapping=false;
    UPROPERTY(Replicated,VisibleAnywhere,BlueprintReadOnly,Category="Patrol") float TapElapsed=0.f;
    UPROPERTY(EditAnywhere,Category="Animation") TObjectPtr<UAnimSequence> TapAnimation;
    UFUNCTION(BlueprintPure) bool IsTapping() const { return bTapping; }
    UFUNCTION(BlueprintPure) float GetTapTime() const { return TapElapsed; }
    UFUNCTION(BlueprintPure) bool IsPatrolComplete() const { return bCompletedFirstRound; }
    UFUNCTION(BlueprintPure) int32 GetFootstepsPlayed() const { return FootstepsPlayed; }
    float GetInteractionReach() const;
    FVector GetInteractionTarget() const;
private:
    enum class EPhase : uint8 { Start, Walk, Turn, Before, Tap, After, Dead };
    EPhase Phase=EPhase::Start;
    float PhaseTime=0.f,NoProgressTime=0.f,LastDistance=BIG_NUMBER,RetryTime=0.f,StepDistance=0.f;
    int32 Waypoint=0,LastStep=-1,FootstepsPlayed=0;
    bool bInteractionDone=false,bInteractionAccepted=false,bCompletedFirstRound=false;
    FVector LastStepPosition=FVector::ZeroVector;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Footsteps;
    UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
    UFUNCTION() void OnRep_Health();
    UFUNCTION(NetMulticast,Unreliable) void MulticastFootstep(uint8 Index,FVector Position);
    void SetPhase(EPhase Next);
    void AdvanceStop();
    bool OperateTarget();
    bool TargetReady() const;
    void UpdateFootsteps(float Dt);
};
