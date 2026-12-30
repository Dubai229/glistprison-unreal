#pragma once
#include "GlistAnimInstance.h"
#include "GlistGuardAnimInstance.generated.h"
UCLASS(Blueprintable,BlueprintType)
class GLISTPRISON_API UGlistGuardAnimInstance : public UGlistAnimInstance
{
    GENERATED_BODY()
public:
    virtual void NativeUpdateAnimation(float Dt) override;
    UPROPERTY(BlueprintReadOnly) bool bWalking=false;
    UPROPERTY(BlueprintReadOnly) bool bTapping=false;
    UPROPERTY(BlueprintReadOnly) float TapTime=0.f;
};
