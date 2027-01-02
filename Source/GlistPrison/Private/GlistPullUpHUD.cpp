#include "GlistCharacter.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GlistPullUpBar.h"
#include "GlistLocalization.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

namespace
{
const FLinearColor White(.94f, .92f, .87f);
const FLinearColor Amber(1.f, .56f, .15f);

class SPullUpPrompt : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SPullUpPrompt) {}
        SLATE_ARGUMENT(APlayerController*, Player)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Player = Args._Player;
        SetVisibility(EVisibility::HitTestInvisible);
    }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(326, 100); }

    virtual void Tick(const FGeometry& Geometry, double Time, float Dt) override
    {
        SLeafWidget::Tick(Geometry, Time, Dt);
        const auto* PC = Player.Get();
        const auto* Character = PC ? Cast<AGlistCharacter>(PC->GetPawn()) : nullptr;
        const auto* Bar = Character && !Character->IsPauseMenuOpen() ? Character->GetPullUpBar() : nullptr;
        const bool bWasActive = bActive;
        bActive = IsValid(Bar);
        if (bActive)
        {
            Left = FMath::FInterpTo(Left, PC->IsInputKeyDown(EKeys::LeftMouseButton) ? 1.f : 0.f, Dt, 24.f);
            Right = FMath::FInterpTo(Right, PC->IsInputKeyDown(EKeys::RightMouseButton) ? 1.f : 0.f, Dt, 24.f);
            Space = Character->GetPullUpKeyPulse();
            const int32 Count = Bar->GetRepetitions();
            Confirmation = Count > Reps ? 1.f : FMath::Max(0.f, Confirmation - Dt * 2.4f);
            Reps = Count;
        }
        else
        {
            Left = Right = Space = Confirmation = 0.f;
            Reps = 0;
        }
        if (bActive || bWasActive)
            Invalidate(EInvalidateWidgetReason::Paint);
    }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
        FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle&, bool) const override
    {
        if (!bActive)
            return Layer;

        const auto Row = G.ToPaintGeometry(FVector2D(326, 74), FSlateLayoutTransform(FVector2D(0, 26)));
        auto Path = [&](const TArray<FVector2D>& Points, FLinearColor Color, float Thickness)
        {
            TArray<FVector2D> Shadow;
            Shadow.Reserve(Points.Num());
            for (const FVector2D& Point : Points)
                Shadow.Add(Point + FVector2D(0, 1));
            FSlateDrawElement::MakeLines(Draw, Layer, Row, Shadow,
                ESlateDrawEffect::None, FLinearColor(0, 0, 0, .8f), true, Thickness + 1.5f);
            FSlateDrawElement::MakeLines(Draw, Layer + 1, Row, Points,
                ESlateDrawEffect::None, Color, true, Thickness);
        };

        const FLinearColor Corners = FMath::Lerp(White.CopyWithNewOpacity(.82f), Amber, Confirmation);
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const FString Count = FString::Printf(TEXT("%s  %d"), *GlistText(TEXT("Repetitions")), Reps);
        const auto CountFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 17);
        const FVector2D CountSize = Measure->Measure(Count, CountFont);
        const FVector2D CountPos(163. - CountSize.X * .5, 0);
        FSlateDrawElement::MakeText(Draw, Layer + 2, G.ToPaintGeometry(CountSize, FSlateLayoutTransform(CountPos + FVector2D(0, 1))),
            Count, CountFont, ESlateDrawEffect::None, FLinearColor(0, 0, 0, .9f));
        FSlateDrawElement::MakeText(Draw, Layer + 3, G.ToPaintGeometry(CountSize, FSlateLayoutTransform(CountPos)),
            Count, CountFont, ESlateDrawEffect::None, FMath::Lerp(White, Amber, Confirmation));
        Path({{14, 1}, {1, 1}, {1, 14}}, Corners, 1.5f);
        Path({{312, 1}, {325, 1}, {325, 14}}, Corners, 1.5f);
        Path({{14, 73}, {1, 73}, {1, 60}}, Corners, 1.5f);
        Path({{312, 73}, {325, 73}, {325, 60}}, Corners, 1.5f);

        const float Drop = 2.f * Space;
        const FLinearColor KeyColor = FMath::Lerp(White, Amber, Space);
        const float Pulse=1.f+.035f*Space;
        const float KX=174.f;
        Path({{KX+40,15+Drop},{KX+119,15+Drop},{KX+128,23+Drop},{KX+128,44+Drop},
            {KX+119,52+Drop},{KX+40,52+Drop},{KX+31,44+Drop},{KX+31,23+Drop},{KX+40,15+Drop}},KeyColor,2.7f*Pulse);
        const FString KeyLabel = GlistText(TEXT("Space")).ToUpper();
        const auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18);
        const FVector2D LabelSize = Measure->Measure(KeyLabel, Font);
        const FVector2D LabelPos = FVector2D(KX+79.5, 59.5 + Drop) - LabelSize * .5;
        FSlateDrawElement::MakeText(Draw, Layer + 2, G.ToPaintGeometry(LabelSize, FSlateLayoutTransform(LabelPos + FVector2D(0, 1))),
            KeyLabel, Font, ESlateDrawEffect::None, FLinearColor(0, 0, 0, .9f));
        FSlateDrawElement::MakeText(Draw, Layer + 3, G.ToPaintGeometry(LabelSize, FSlateLayoutTransform(LabelPos)),
            KeyLabel, Font, ESlateDrawEffect::None, KeyColor);

        Path({{82,33},{94,33}},White,2.f);Path({{88,27},{88,39}},White,2.f);
        Path({{157,33},{182,33},{175,26}},White.CopyWithNewOpacity(.75f),2.f);
        Path({{182,33},{175,40}},White.CopyWithNewOpacity(.75f),2.f);

        auto Mouse = [&](float X, bool bRight, float Pressed)
        {
            const float Y = 11.f + 2.f * Pressed;
            const FLinearColor Color = FMath::Lerp(White, Amber, Pressed);
            Path({{X, Y + 16}, {X + 1, Y + 10}, {X + 5, Y + 4}, {X + 10, Y + 1}, {X + 15, Y},
                {X + 20, Y + 1}, {X + 25, Y + 4}, {X + 29, Y + 10}, {X + 30, Y + 16},
                {X + 30, Y + 27}, {X + 28, Y + 34}, {X + 23, Y + 40}, {X + 15, Y + 43},
                {X + 7, Y + 40}, {X + 2, Y + 34}, {X, Y + 27}, {X, Y + 16}}, Color, 2.5f);
            Path({{X, Y + 18}, {X + 30, Y + 18}}, Color, 2.f);
            Path({{X + 15, Y + 1}, {X + 15, Y + 18}}, Color, 1.7f);
            const float Sign = bRight ? 1.f : -1.f;
            Path({{X + 15 + Sign * 3, Y + 5}, {X + 15 + Sign * 7, Y + 7},
                {X + 15 + Sign * 10, Y + 11}, {X + 15 + Sign * 11, Y + 15}, {X + 15 + Sign * 3, Y + 15}},
                Color, 5.f);
        };
        Mouse(36, false, Left);
        Mouse(110, true, Right);
        return Layer + 3;
    }

private:
    TWeakObjectPtr<APlayerController> Player;
    bool bActive = false;
    float Left = 0.f, Right = 0.f, Space = 0.f, Confirmation = 0.f;
    int32 Reps = 0;
};
}

TSharedRef<SWidget> MakeGlistPullUpPrompt(APlayerController* Player)
{
    return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 82)
        [SNew(SPullUpPrompt).Player(Player)];
}
