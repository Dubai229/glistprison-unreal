#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GlistControlsHUD.generated.h"
class SWidget;
class UMaterialInterface;
class UTexture2D;

/** Local, non-interactive controls legend. Does not change input or level content. */
UCLASS()
class GLISTPRISON_API AGlistControlsHUD : public AHUD
{
    GENERATED_BODY()
public:
    AGlistControlsHUD();
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<UTexture2D> VitalsAtlas;
    TSharedPtr<SWidget> ControlsWidget;
    TSharedPtr<SWidget> GateHintWidget;
    TSharedPtr<SWidget> StaminaWidget;
    TSharedPtr<SWidget> PullUpWidget;
    void AttachControls();
};
