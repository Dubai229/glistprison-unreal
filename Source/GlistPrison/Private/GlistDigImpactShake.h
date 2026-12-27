#pragma once

#include "Camera/CameraShakeBase.h"
#include "GlistDigImpactShake.generated.h"

UCLASS()
class UGlistDigImpactPattern final : public UCameraShakePattern
{
    GENERATED_BODY()

    void GetShakePatternInfoImpl(FCameraShakeInfo& Info) const override { Info.Duration = .18f; }
    void StartShakePatternImpl(const FCameraShakePatternStartParams&) override { Elapsed = 0.f; }
    bool IsFinishedImpl() const override { return Elapsed >= .18f; }
    void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& Result) override
    {
        Elapsed += Params.DeltaTime;
        const float Envelope = 1.f - FMath::Clamp(Elapsed / .18f, 0.f, 1.f);
        Result.Rotation.Pitch = FMath::Sin(Elapsed * 41.f) * Envelope * Envelope * .65f;
    }

    float Elapsed = 0.f;
};

UCLASS()
class UGlistDigImpactShake final : public UCameraShakeBase
{
    GENERATED_BODY()

public:
    explicit UGlistDigImpactShake(const FObjectInitializer& Initializer) : Super(Initializer)
    {
        SetRootShakePattern(CreateDefaultSubobject<UGlistDigImpactPattern>(TEXT("Impact")));
    }
};
