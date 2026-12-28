#include "GlistCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GlistBenchPress.h"

namespace
{
float SmoothMouse(float& State,float Value,float Dt)
{
    // A short time constant removes frame-sized mouse steps while preserving total input.
    const float Alpha=1.f-FMath::Exp(-22.f*FMath::Clamp(Dt,.001f,.1f));
    State=FMath::Lerp(State,Value,Alpha);
    if(FMath::Abs(State)<.00001f)State=0;
    return State*.6f;
}
}
void AGlistCharacter::LookYaw(float Value)
{
    if(IsSleeping()||IsPauseMenuOpen()||IsGateKeypadOpen()||Cast<AGlistBenchPress>(GetPullUpBar())){SmoothedLookYaw=0;return;}
    AddControllerYawInput(SmoothMouse(SmoothedLookYaw,Value,GetWorld()->GetDeltaSeconds()));
}
void AGlistCharacter::LookPitch(float Value)
{
    if(IsSleeping()||IsPauseMenuOpen()||IsGateKeypadOpen()||Cast<AGlistBenchPress>(GetPullUpBar())){SmoothedLookPitch=0;return;}
    AddControllerPitchInput(SmoothMouse(SmoothedLookPitch,Value,GetWorld()->GetDeltaSeconds()));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistMouseSmoothingTest,"Glist.Camera.MouseResponse",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistMouseSmoothingTest::RunTest(const FString&)
{
    for(int32 FPS:{30,60,144})
    {
        float State=0,Total=0;const int32 InputFrames=FMath::RoundToInt(FPS*.1f);
        for(int32 I=0;I<FPS;++I)Total+=SmoothMouse(State,I<InputFrames?60.f/InputFrames:0.f,1.f/FPS);
        TestTrue(TEXT("Frame rate does not change final mouse sensitivity"),FMath::IsNearlyEqual(Total,36.f,.01f));
        TestTrue(TEXT("A stopped mouse has no lingering camera drift"),FMath::Abs(State)<.0001f);
    }
    return true;
}
#endif
