#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace GlistInteractionStyle
{
inline const FLinearColor Ink(.88f, .82f, .71f);
inline const FLinearColor Amber(.83f, .44f, .025f);

class SMetalFrame final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMetalFrame) {} SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        SetVisibility(EVisibility::HitTestInvisible);
    }

    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const auto Size = Geometry.GetLocalSize();
        const float W = Size.X;
        const float H = Size.Y;
        const float Cut = FMath::Min(12.f, H * .18f);
        const FVector2f Corners[] = {{Cut, 1}, {W-Cut, 1}, {W-1, Cut}, {W-1, H-Cut},
            {W-Cut, H-1}, {Cut, H-1}, {1, H-Cut}, {1, Cut}};
        const FLinearColor Tint = Style.GetColorAndOpacityTint();
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indices;
        for (const FVector2f Point : Corners)
        {
            const FLinearColor Fill = FMath::Lerp(FLinearColor(.028f, .023f, .017f, .84f),
                FLinearColor(.011f, .009f, .007f, .94f), Point.Y / FMath::Max(H, 1.f));
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                Geometry.GetAccumulatedRenderTransform(), Point, FVector2f(.5f, .5f), (Fill * Tint).ToFColor(true)));
        }
        for (SlateIndex I = 1; I < 7; ++I) Indices.Append({0, I, SlateIndex(I+1)});
        const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
        FSlateDrawElement::MakeCustomVerts(Draw, Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White),
            Vertices, Indices, nullptr, 0, 0);

        auto Stroke = [&](TArray<FVector2D> Points, const FLinearColor& Color, float Thickness)
        {
            FSlateDrawElement::MakeLines(Draw, Layer+1, Geometry.ToPaintGeometry(), MoveTemp(Points),
                ESlateDrawEffect::None, Color * Tint, true, Thickness);
        };
        TArray<FVector2D> Rim;
        for (const FVector2f Point : Corners) Rim.Add(FVector2D(Point));
        Rim.Add(FVector2D(Corners[0]));
        Stroke(Rim, FLinearColor(.56f, .47f, .35f, .65f), 1.f);
        for (int32 Index = 1; Index < 8; Index += 2)
        {
            const FVector2D A = Rim[Index];
            const FVector2D B = Rim[Index+1];
            const FVector2D Before = A + (Rim[Index-1]-A).GetSafeNormal() * 12;
            const FVector2D After = B + (Rim[(Index+2)%8]-B).GetSafeNormal() * 12;
            Stroke({Before, A, B, After}, FLinearColor(.73f, .63f, .48f, .9f), 2.f);
            Stroke({Before + (A-Before)*.35, Before + (A-Before)*.65},
                FLinearColor(.13f, .09f, .055f, .9f), 1.f);
        }
        return Layer+1;
    }
};

inline TSharedRef<SWidget> KeyAction(TAttribute<FText> Action, float KeySize = 30.f, int32 FontSize = 15)
{
    static const FSlateRoundedBoxBrush Key(FLinearColor(.52f, .44f, .32f), 4.f,
        FLinearColor(.78f, .70f, .57f), 1.4f);
    static const FSlateRoundedBoxBrush Gold(Amber, 1.f);
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(KeySize).HeightOverride(KeySize)
            [
                SNew(SBorder).BorderImage(&Key).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0)
                [
                    SNew(STextBlock).Text(FText::FromString(TEXT("E")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize+3))
                    .ColorAndOpacity(FLinearColor(.025f, .018f, .012f))
                    .ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(FLinearColor(.8f, .72f, .56f, .65f))
                ]
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0)
        [
            SNew(SBox).WidthOverride(3).HeightOverride(KeySize*.78f)[SNew(SBorder).BorderImage(&Gold)]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(STextBlock).Text(MoveTemp(Action)).Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize))
            .ColorAndOpacity(Ink).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(FLinearColor::Black)
        ];
}

class SHazardStripes final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SHazardStripes) {} SLATE_END_ARGS()

    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    FVector2D ComputeDesiredSize(float) const override { return {38, 16}; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const double X = 3 + Index * 10;
            FSlateDrawElement::MakeLines(Draw, Layer, Geometry.ToPaintGeometry(), TArray<FVector2D>{{X, 13}, {X+11, 3}},
                ESlateDrawEffect::None, Amber * Style.GetColorAndOpacityTint(), true, 4.f);
        }
        return Layer;
    }
};
}
