#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlistRoomDoor.h"
#include "GlistLiftGate.generated.h"
UCLASS(Blueprintable)
class GLISTPRISON_API AGlistLiftGate : public AActor
{
    GENERATED_BODY()
public:
    AGlistLiftGate();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category="Gate") TArray<TObjectPtr<AActor>> Leaves;
    UPROPERTY(EditAnywhere,Category="Gate") FVector Travel=FVector(0,0,290);
    UPROPERTY(EditAnywhere,Category="Gate") float Duration=2.5f;
    UFUNCTION(BlueprintCallable) bool SetOpenForGuard(ACharacter* Guard,bool bOpen=true);
    UFUNCTION(BlueprintPure) float GetProgress() const;
    UFUNCTION(BlueprintPure) bool IsOpen() const { return Motion.bOpen && GetProgress()>.99f; }
private:
    friend class AGlistCellDoorControl;
    UPROPERTY(ReplicatedUsing=OnRep_Motion) FRoomDoorMotion Motion;
    TArray<FVector> Closed;
    UFUNCTION() void OnRep_Motion();
    UFUNCTION(NetMulticast,Unreliable) void MulticastSound();
    void Apply();
    bool SetOpen(bool bOpen);
    bool Occupied() const;
    double Clock() const;
};
