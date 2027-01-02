#include "GlistCharacter.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GlistActionAudio.h"
#include "GlistInteractionStyle.h"
#include "GlistLocalization.h"
#include "GlistSafe.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SGlistSafeDial : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SGlistSafeDial) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, AGlistCharacter* Owner, AGlistSafe* Target)
    {
        User = Owner;
        Safe = Target;
        ChildSlot
        [
            SNew(SOverlay)
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(12.f, 12.f, 12.f, 53.f)
            [
                SNew(SOverlay)
                + SOverlay::Slot()[SNew(GlistInteractionStyle::SMetalFrame)]
                + SOverlay::Slot().Padding(16.f, 9.f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 4.f)
                    [
                        SNew(STextBlock).Text_Lambda([]{ return GlistLabel(TEXT("Code accepted")); })
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
                        .ColorAndOpacity(FLinearColor(.69f, .87f, .66f))
                        .Visibility_Lambda([this]{ return IsReady() ? EVisibility::Visible : EVisibility::Collapsed; })
                    ]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12))
                        .ColorAndOpacity(FLinearColor(.88f, .86f, .80f))
                        .Text_Lambda([this]
                        {
                            return GlistLabel(IsReady() ? TEXT("Press E to leave, then turn the handle") :
                                TEXT("Wheel / A D to turn · E to leave"));
                        })
                    ]
                ]
            ]
        ];
    }

    bool SupportsKeyboardFocus() const override { return true; }

    FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
    {
        const FKey Key = Event.GetKey();
        if (Key == EKeys::E || Key == EKeys::Escape)
        {
            if (auto* Player = User.Get())
            {
                const TSharedRef<SWidget> KeepAlive = AsShared();
                Player->CloseGateKeypad();
            }
            return FReply::Handled();
        }
        if (Key == EKeys::A || Key == EKeys::Left) Turn(-1);
        if (Key == EKeys::D || Key == EKeys::Right) Turn(1);
        return FReply::Handled();
    }

    FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
    {
        Turn(Event.GetWheelDelta() > 0.f ? 1 : -1);
        return FReply::Handled();
    }

private:
    bool IsReady() const { return Safe.IsValid() && Safe->IsDialReady(); }

    void Turn(int32 Direction)
    {
        if (!IsReady() && User.IsValid() && Safe.IsValid()) User->ServerTurnSafeDial(Safe.Get(), Direction);
    }

    TWeakObjectPtr<AGlistCharacter> User;
    TWeakObjectPtr<AGlistSafe> Safe;
};

class SGlistWallSafeKeypad : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SGlistWallSafeKeypad) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, AGlistCharacter* Owner, AGlistSafe* Target)
    {
        User = Owner;
        Safe = Target;
        CodeLength = Target->GetKeypadCodeLength();
        SetCanTick(true);
        using namespace GlistInteractionStyle;
        KeyStyle = MakeButtonStyle(FLinearColor(.068f,.055f,.041f), FLinearColor(.38f,.32f,.25f));
        ClearStyle = MakeButtonStyle(FLinearColor(.095f,.035f,.028f), FLinearColor(.49f,.22f,.17f));
        LeaveStyle = MakeButtonStyle(FLinearColor(.020f,.017f,.012f), Amber);
        CloseStyle = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource())
            .SetPressed(FSlateNoResource()).SetNormalPadding(0).SetPressedPadding(0);

        const auto Content = SNew(SVerticalBox);
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 18)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SHazardStripes)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0)
            [SNew(SBox).WidthOverride(4).HeightOverride(27)[SNew(SBorder).BorderImage(&Accent)]]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STextBlock).Text_Lambda([]{ return GlistLabel(TEXT("Safe code")); })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 23)).ColorAndOpacity(Ink)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14,0,0,0)[SNew(SHazardStripes)]
        ];
        const auto Digits = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < CodeLength; ++Index)
        {
            Digits->AddSlot().AutoWidth().Padding(3,0)
            [
                SNew(SBox).WidthOverride(CodeLength == 8 ? 44.f : 47.f).HeightOverride(49)
                [
                    SNew(SBorder).BorderImage(&DigitBrush).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0)
                    [
                        SNew(STextBlock).Text_Lambda([this,Index]
                        {
                            return FText::FromString(Index < Entry.Len() ? FString::Chr(Entry[Index]) : TEXT("–"));
                        }).Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
                        .ColorAndOpacity_Lambda([this]{ return bSuccess ? SuccessInk : Ink; })
                    ]
                ]
            ];
        }
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,14)[Digits];
        for (int32 Row = 0; Row < 4; ++Row)
        {
            const auto Keys = SNew(SHorizontalBox);
            for (int32 Col = 0; Col < 3; ++Col)
            {
                const int32 Key = Row < 3 ? 1 + Row * 3 + Col : (Col == 0 ? ClearEntry : Col == 1 ? 0 : DeleteDigit);
                const FText Label = Key >= 0 ? FText::AsNumber(Key) :
                    FText::FromString(Key == ClearEntry ? TEXT("C") : TEXT("⌫"));
                Keys->AddSlot().AutoWidth().Padding(4,3)
                [
                    SNew(SBox).WidthOverride(84).HeightOverride(36)
                    [
                        SNew(SButton).ButtonStyle(Key == ClearEntry ? &ClearStyle : &KeyStyle)
                        .IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(0)
                        .ToolTipText(Key >= 0 ? FText::GetEmpty() : GlistLabel(Key == ClearEntry ? TEXT("Clear") : TEXT("Delete digit")))
                        .IsEnabled_Lambda([this]{ return !bPending && !bSuccess; })
                        .OnClicked_Lambda([this,Key]{ Press(Key); return FReply::Handled(); })
                        [SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold",21)).ColorAndOpacity(Ink)]
                    ]
                ];
            }
            Content->AddSlot().AutoHeight().HAlign(HAlign_Center)[Keys];
        }
        Content->AddSlot().AutoHeight().Padding(10,12,10,7)
        [SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(&Divider)]];
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center)
        [
            SNew(STextBlock).Text_Lambda([this]{ return GlistLabel(Status); }).WrapTextAt(360.f)
            .Justification(ETextJustify::Center).Font(FCoreStyle::GetDefaultFontStyle("Regular",13))
            .ColorAndOpacity_Lambda([this]{ return bSuccess ? SuccessInk : bError ?
                FLinearColor(.95f,.50f,.37f) : Ink; })
        ];
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,13,0,0)
        [
            SNew(SButton).ButtonStyle(&LeaveStyle).IsFocusable(false).ContentPadding(FMargin(18,6))
            .OnClicked_Lambda([this]{ Close(); return FReply::Handled(); })
            [KeyAction(TAttribute<FText>::CreateLambda([]{ return GlistLabel(TEXT("Back to safe")); }), 27, 16)]
        ];
        ChildSlot
        [
            SNew(SOverlay)
            + SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(5.f)]
            + SOverlay::Slot()[SNew(SBorder).BorderImage(&Dim)]
            + SOverlay::Slot().Padding(16)
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [
                    SNew(SBox).WidthOverride(454)
                    [
                        SNew(SOverlay)
                        + SOverlay::Slot()[SNew(SMetalFrame)]
                        + SOverlay::Slot().Padding(16)[Content]
                        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,5,8,0)
                        [
                            SNew(SButton).ButtonStyle(&CloseStyle).IsFocusable(false).ContentPadding(FMargin(6,0))
                            .ToolTipText(GlistLabel(TEXT("Close"))).OnClicked_Lambda([this]{ Close(); return FReply::Handled(); })
                            [
                                SNew(STextBlock).Text(FText::FromString(TEXT("×")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Bold",24)).ColorAndOpacity(Ink)
                            ]
                        ]
                    ]
                ]
            ]
        ];
    }

    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override
    {
        if (Event.IsRepeat()) return FReply::Handled();
        const FKey Key = Event.GetKey();
        if (Key == EKeys::Escape || Key == EKeys::E) Close();
        else if (Key == EKeys::Enter && bSuccess) Close();
        else if (Key == EKeys::BackSpace) Press(DeleteDigit);
        else if (Key == EKeys::Delete || Key == EKeys::C) Press(ClearEntry);
        else
        {
            const FKey NumberKeys[] = {EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,
                EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
            const FKey NumpadKeys[] = {EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,
                EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
            for (int32 Digit = 0; Digit < 10; ++Digit)
                if (Key == NumberKeys[Digit] || Key == NumpadKeys[Digit]) { Press(Digit); break; }
        }
        return FReply::Handled();
    }

    void Tick(const FGeometry& Geometry, double Time, float DeltaTime) override
    {
        SCompoundWidget::Tick(Geometry, Time, DeltaTime);
        if (auto* Player = User.Get(); Player && (!Safe.IsValid() || !Safe->CanUseKeypad(*Player))) Close();
    }

    void OnResult(int32 Result)
    {
        bPending = false;
        bSuccess = Result == 1;
        bError = !bSuccess;
        if (bSuccess)
            Status = TEXT("Code accepted. Press E, then turn the lever.");
        else
        {
            Entry.Reset();
            Status = Result == 2 ? TEXT("Locked. Wait 8 seconds.") : TEXT("Incorrect code");
        }
    }

private:
    static FButtonStyle MakeButtonStyle(FLinearColor Fill, FLinearColor Rim)
    {
        return FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(Fill, 8.f, Rim, 1.f))
            .SetHovered(FSlateRoundedBoxBrush(Fill + FLinearColor(.035f,.025f,.012f,0), 8.f, GlistInteractionStyle::Amber, 1.3f))
            .SetPressed(FSlateRoundedBoxBrush(Fill*.76f, 8.f, GlistInteractionStyle::Amber, 1.3f))
            .SetDisabled(FSlateRoundedBoxBrush(FLinearColor(.028f,.023f,.018f), 8.f, FLinearColor(.18f,.15f,.12f), 1.f))
            .SetNormalPadding(0).SetPressedPadding(0);
    }

    void Press(int32 Key)
    {
        auto* Player = User.Get();
        if (bPending || bSuccess || !Player || !Safe.IsValid()) return;
        GlistAudio::PlayUI(Player, TEXT("KeypadTouch"), .2f);
        if (Key == ClearEntry) Entry.Reset();
        else if (Key == DeleteDigit) Entry.LeftChopInline(1);
        else Entry.AppendInt(Key);
        bError = false;
        Status = TEXT("Use number keys or click the buttons");
        if (Entry.Len() != CodeLength) return;
        bPending = true;
        Status = TEXT("Checking…");
        Player->ServerSubmitWallSafeCode(Safe.Get(), Entry);
    }

    void Close()
    {
        const TSharedRef<SWidget> KeepAlive = AsShared();
        if (auto* Player = User.Get()) Player->CloseGateKeypad();
    }

    TWeakObjectPtr<AGlistCharacter> User;
    TWeakObjectPtr<AGlistSafe> Safe;
    FString Entry;
    const TCHAR* Status = TEXT("Use number keys or click the buttons");
    int32 CodeLength = 0;
    static constexpr int32 ClearEntry = -1;
    static constexpr int32 DeleteDigit = -2;
    bool bPending = false;
    bool bSuccess = false;
    bool bError = false;
    FButtonStyle KeyStyle, ClearStyle, CloseStyle, LeaveStyle;
    FSlateRoundedBoxBrush DigitBrush{FLinearColor(.020f,.017f,.012f),8.f,FLinearColor(.47f,.40f,.32f),1.2f};
    FSlateRoundedBoxBrush Accent{GlistInteractionStyle::Amber,1.f};
    FSlateRoundedBoxBrush Divider{FLinearColor(.54f,.45f,.34f,.65f),0.f};
    FSlateRoundedBoxBrush Dim{FLinearColor(0,0,0,.36f),0.f};
    const FLinearColor SuccessInk{.63f,.83f,.52f};
};
}

void AGlistCharacter::OpenSafeDial(AGlistSafe& Safe)
{
    auto* PC = Cast<APlayerController>(Controller);
    auto* Viewport = GetWorld()->GetGameViewport();
    if (IsPauseMenuOpen() || IsGateKeypadOpen() || !PC || !PC->IsLocalController() ||
        !PC->GetLocalPlayer() || !Viewport) return;

    FVector CameraLocation;
    FRotator CameraRotation;
    float CameraFov;
    if (!Safe.GetDialView(*this, CameraLocation, CameraRotation, CameraFov)) return;
    FActorSpawnParameters CameraParams;
    CameraParams.ObjectFlags |= RF_Transient;
    CameraParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Camera = GetWorld()->SpawnActor<ACameraActor>(CameraLocation, CameraRotation, CameraParams);
    if (!Camera) return;
    int32 Width, Height;
    PC->GetViewportSize(Width, Height);
    const float Aspect = Height > 0 ? FMath::Max(16.f / 9.f, float(Width) / Height) : 16.f / 9.f;
    const float FramingFov = FMath::RadiansToDegrees(2.f * FMath::Atan(
        FMath::Tan(FMath::DegreesToRadians(CameraFov * .5f)) * Aspect / (16.f / 9.f)));
    Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
    Camera->GetCameraComponent()->SetFieldOfView(FramingFov);
    ActiveDialSafe = &Safe;
    SafeDialCamera = Camera;
    SafePreviousViewTarget = PC->GetViewTarget();
    PC->SetViewTargetWithBlend(Camera, .36f, VTBlend_Cubic, 0.f, true);

    GateKeypadWidget = SNew(SGlistSafeDial, this, &Safe);
    Viewport->AddViewportWidgetForPlayer(PC->GetLocalPlayer(), GateKeypadWidget.ToSharedRef(), 100);
    RequestSprint(false);
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(GateKeypadWidget);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
}

void AGlistCharacter::UpdateSafeDialMode()
{
    if (!SafeDialCamera.IsValid()) return;
    const auto* Safe = ActiveDialSafe.Get();
    if (!Safe || !Safe->CanTurnDial(*this)) CloseGateKeypad();
}

void AGlistCharacter::ServerTurnSafeDial_Implementation(AGlistSafe* Safe, int32 Direction)
{
    if (IsValid(Safe) && Safe->GetWorld() == GetWorld() && !IsSeated() && !IsSleeping() && !GetPullUpBar())
        Safe->TurnDial(*this, Direction);
}

void AGlistCharacter::OpenWallSafeKeypad(AGlistSafe& Safe)
{
    auto* PC = Cast<APlayerController>(Controller);
    auto* Viewport = GetWorld()->GetGameViewport();
    if (IsPauseMenuOpen() || IsGateKeypadOpen() || !PC || !PC->IsLocalController() ||
        !PC->GetLocalPlayer() || !Viewport || !Safe.CanUseKeypad(*this)) return;

    ActiveWallSafe = &Safe;
    GateKeypadWidget = SNew(SGlistWallSafeKeypad, this, &Safe);
    Viewport->AddViewportWidgetForPlayer(PC->GetLocalPlayer(), GateKeypadWidget.ToSharedRef(), 100);
    RequestSprint(false);
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    PC->bShowMouseCursor = true;
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(GateKeypadWidget);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
}

void AGlistCharacter::ServerSubmitWallSafeCode_Implementation(AGlistSafe* Safe, const FString& Code)
{
    int32 Result = 0;
    if (IsValid(Safe) && Safe->GetWorld() == GetWorld() && !IsSeated() && !IsSleeping() && !GetPullUpBar())
        Result = Safe->SubmitKeypad(*this, Code);
    ClientWallSafeCodeResult(Safe, Result);
}

void AGlistCharacter::ClientWallSafeCodeResult_Implementation(AGlistSafe* Safe, int32 Result)
{
    if (Safe && ActiveWallSafe.Get() == Safe && GateKeypadWidget.IsValid())
        StaticCastSharedPtr<SGlistWallSafeKeypad>(GateKeypadWidget)->OnResult(Result);
}
