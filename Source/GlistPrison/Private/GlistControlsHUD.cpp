#include "GlistControlsHUD.h"
#include "GlistLocalization.h"
#include "GlistCharacter.h"
#include "GlistGameplaySettings.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MaterialShared.h"
#endif
TSharedRef<SWidget> MakeGlistInteractionHint(APlayerController* Controller);
TSharedRef<SWidget> MakeGlistPullUpPrompt(APlayerController* Controller);

namespace
{
const FLinearColor Ink(.88f,.88f,.85f,1.f);
const FLinearColor Muted(.43f,.43f,.41f,1.f);

class SStaminaMeter : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SStaminaMeter) : _Player(nullptr), _Health(false), _Artwork(nullptr), _Atlas(nullptr), _BakeAtlas(false) {} SLATE_ARGUMENT(APlayerController*,Player) SLATE_ARGUMENT(bool,Health) SLATE_ARGUMENT(UMaterialInterface*,Artwork) SLATE_ARGUMENT(UTexture2D*,Atlas) SLATE_ARGUMENT(bool,BakeAtlas) SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Player=Args._Player;bHealth=Args._Health;Artwork.Reset(Args._Artwork);
        Atlas.Reset(Args._Atlas);bBaking=Args._BakeAtlas;
        if(Atlas.IsValid())
        {
            IconBrush.SetResourceObject(Atlas.Get());BarBrush.SetResourceObject(Atlas.Get());
            IconBrush.DrawAs=BarBrush.DrawAs=ESlateBrushDrawType::Image;
        }
        else if(bBaking&&Artwork.IsValid())
        {
#if WITH_EDITOR
            // Native HUD defaults load before the editor RHI. Prepare this UI material once, after it exists.
            static TWeakObjectPtr<UMaterial> PreparedMaterial;
            auto* Material=Artwork->GetMaterial();
            if(PreparedMaterial.Get()!=Material)
            {
                Material->ForceRecompileForRendering(EMaterialShaderPrecompileMode::Synchronous);
                FAssetCompilingManager::Get().FinishAllCompilation();
                if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
                PreparedMaterial=Material;
            }
#endif
            IconInk.Reset(UMaterialInstanceDynamic::Create(Artwork.Get(),GetTransientPackage()));
            BarInk.Reset(UMaterialInstanceDynamic::Create(Artwork.Get(),GetTransientPackage()));
            const FVector4f Icon=bHealth?FVector4f(36,36,35,35):FVector4f(39,84,29,40);
            IconInk->SetVectorParameterValue("InkOrigin",FLinearColor(Icon.X/623.f,Icon.Y/141.f,0,0));
            IconInk->SetVectorParameterValue("InkSize",FLinearColor(Icon.Z/623.f,Icon.W/141.f,0,0));
            BarInk->SetVectorParameterValue("InkOrigin",FLinearColor(90.f/623.f,(bHealth?40.f:91.f)/141.f,0,0));
            BarInk->SetVectorParameterValue("InkSize",FLinearColor(450.f/623.f,(bHealth?80.f:26.f)/141.f,0,0));
            IconBrush.SetResourceObject(IconInk.Get());BarBrush.SetResourceObject(BarInk.Get());
            IconBrush.DrawAs=BarBrush.DrawAs=ESlateBrushDrawType::Image;
            IconBrush.ImageSize=FVector2D(28,32);
            BarBrush.ImageSize=FVector2D(bHealth?390:351,bHealth?69:18);
        }
        SetVisibility(EVisibility::HitTestInvisible);
    }
    virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(bHealth?430:391,24);}
    virtual void Tick(const FGeometry& G,double Time,float Dt) override
    {
        SLeafWidget::Tick(G,Time,Dt);Clock=Time;
        const auto* C=Player.IsValid()?Cast<AGlistCharacter>(Player->GetPawn()):nullptr;
        Display=FMath::FInterpTo(Display,C?(bHealth?C->GetHealthRatio():C->GetStaminaRatio()):1.f,Dt,9.f);
        if(BarInk.IsValid())BarInk->SetVectorParameterValue("InkSize",FLinearColor(450.f*Display/623.f,(bHealth?80.f:26.f)/141.f,0,0));
    }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Draw,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        const FVector2D Size(G.GetLocalSize().X-40,G.GetLocalSize().Y*(bHealth?1.f:.75f));const float Width=Size.X*Display;
        const FVector2D BarOffset(40,(G.GetLocalSize().Y-Size.Y)*.5f);
        const FVector2D TrackSize=Size+FVector2D(bHealth?0.f:24.f,0.f);
        const FLinearColor Tint=Style.GetColorAndOpacityTint();
        if(Atlas.IsValid())
        {
            FSlateDrawElement::MakeBox(Draw,Layer,G.ToPaintGeometry(TrackSize,FSlateLayoutTransform(BarOffset)),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,FLinearColor(.025f,.021f,.012f,.14f)*Tint);
            auto Sprite=[&](FSlateBrush Brush,FVector2D Position,FVector2D Dimensions,FVector2f Source,FVector2f Extent)
            {
                Brush.SetUVRegion(FBox2f(Source/FVector2f(500,200),(Source+Extent)/FVector2f(500,200)));
                FSlateDrawElement::MakeBox(Draw,Layer+1,G.ToPaintGeometry(Dimensions,FSlateLayoutTransform(Position)),&Brush,ESlateDrawEffect::None,Tint);
            };
            if(bHealth)Sprite(IconBrush,{0,-2},{28,28},{8,6},{28,28});
            else Sprite(IconBrush,{3,-5},{23,32},{11,103},{23,32});
            if(Width>.5f)Sprite(BarBrush,BarOffset,{Width,bHealth?Size.Y*80.f/28.f:Size.Y},
                {48,bHealth?8.f:111.f},{(bHealth?390.f:351.f)*Display,bHealth?24.f*80.f/28.f:18.f});
            return Layer+1;
        }
        if(bBaking&&Artwork.IsValid())
        {
            // Use the owner's actual cracked ink. UV clipping removes HP without stretching its cracks.
            auto Sprite=[&](FVector2f Position,FVector2f Dimensions,const FSlateBrush& Brush)
            {
                FSlateDrawElement::MakeBox(Draw,Layer+1,G.ToPaintGeometry(FVector2D(Dimensions),FSlateLayoutTransform(FVector2D(Position))),&Brush,ESlateDrawEffect::None,Tint);
            };
            if(bHealth)Sprite(FVector2f(0,-2),FVector2f(28,28),IconBrush);
            else Sprite(FVector2f(3,-5),FVector2f(23,32),IconBrush);
            if(Width>.5f)
            {
                if(bHealth)Sprite(FVector2f(BarOffset),FVector2f(Width,Size.Y*80.f/28.f),BarBrush);
                else Sprite(FVector2f(BarOffset),FVector2f(Width,Size.Y),BarBrush);
            }
            return Layer+1;
        }
        TArray<FSlateVertex> Vertices;TArray<SlateIndex> Indices;
        const FColor IconColor=(FLinearColor(1.f,bHealth?.12f:.94f,bHealth?.13f:.60f,1.f)*Tint).ToFColor(true);
        auto Vertex=[&](FVector2f P){Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(G.GetAccumulatedRenderTransform(),P,FVector2f(.5f,.5f),IconColor));};
        if(bHealth)
        {
            Vertex(FVector2f(14,11));
            for(int32 I=0;I<=48;++I)
            {
                const float T=2.f*PI*I/48.f;
                Vertex(FVector2f(14+11.f*FMath::Pow(FMath::Sin(T),3),11-.7f*(13*FMath::Cos(T)-5*FMath::Cos(2*T)-2*FMath::Cos(3*T)-FMath::Cos(4*T))));
                if(I>0){Indices.Add(0);Indices.Add(I);Indices.Add(I+1);}
            }
        }
        else
        {
            for(FVector2f P:{FVector2f(17,0),FVector2f(5,14),FVector2f(12,14),FVector2f(8,26),FVector2f(23,9),FVector2f(16,9)})Vertex(P);
            Indices={0,1,2,0,2,5,2,3,4,2,4,5};
        }
        FSlateDrawElement::MakeCustomVerts(Draw,Layer,FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush")),Vertices,Indices,nullptr,0,0);
        static const FSlateRoundedBoxBrush Back(FLinearColor::White,2.f);
        FSlateDrawElement::MakeBox(Draw,Layer,G.ToPaintGeometry(TrackSize,FSlateLayoutTransform(BarOffset)),&Back,ESlateDrawEffect::None,FLinearColor(.025f,.021f,.012f,.28f)*Tint);
        if(Width>.5f)
        {
            TArray<FSlateGradientStop> Stops;
            for(int32 I=0;I<=12;++I)
            {
                const float X=I/12.f;
                FLinearColor Color=bHealth?FLinearColor(1.f,.12f,.13f,.98f):FMath::Lerp(FLinearColor(1.f,.94f,.70f,.98f),FLinearColor(.07f,.055f,.025f,.06f),X*X*(3-2*X));
                const float Shine=bHealth?0.f:.075f*FMath::Exp(-FMath::Square((X-FMath::Frac(float(Clock)*.13f))/.18f));
                Color.R+=Shine;Color.G+=Shine;Color.B+=Shine*.7f;
                Stops.Emplace(FVector2D(X*Width,0),Color*Style.GetColorAndOpacityTint());
            }
            const auto Geometry=G.ToPaintGeometry(FVector2D(Width,Size.Y),FSlateLayoutTransform(BarOffset));
            FSlateDrawElement::MakeGradient(Draw,Layer+1,Geometry,Stops,Orient_Vertical,ESlateDrawEffect::None,FVector4f(2));
            // Thin warm edge fades into the same dark tail as the reference.
            FSlateDrawElement::MakeGradient(Draw,Layer+2,G.ToPaintGeometry(FVector2D(Width,1),FSlateLayoutTransform(BarOffset)),Stops,Orient_Vertical);
        }
        return Layer+2;
    }
private:
    TWeakObjectPtr<APlayerController> Player;
    TStrongObjectPtr<UMaterialInterface> Artwork;
    TStrongObjectPtr<UTexture2D> Atlas;
    TStrongObjectPtr<UMaterialInstanceDynamic> IconInk,BarInk;
    FSlateBrush IconBrush,BarBrush;
    bool bHealth=false;
    bool bBaking=false;
    float Display=1.f;double Clock=0;
};

class SControllerGlyph : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SControllerGlyph) {} SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(23,18); }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Draw,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        static const FSlateRoundedBoxBrush Body(FLinearColor::White,3.f);
        const FLinearColor White=Ink*Style.GetColorAndOpacityTint();
        auto Box=[&](FVector2D Position,FVector2D Size,FLinearColor Color)
        {
            FSlateDrawElement::MakeBox(Draw,Layer,G.ToPaintGeometry(Size,FSlateLayoutTransform(Position)),&Body,ESlateDrawEffect::None,Color);
        };
        Box(FVector2D(2,4),FVector2D(19,10),White);
        Box(FVector2D(1,8),FVector2D(6,9),White);
        Box(FVector2D(16,8),FVector2D(6,9),White);
        const FLinearColor Dark(.06f,.06f,.055f,White.A);
        Box(FVector2D(5,7),FVector2D(6,2),Dark); Box(FVector2D(7,5),FVector2D(2,6),Dark);
        Box(FVector2D(15,6),FVector2D(2,2),Dark); Box(FVector2D(17,9),FVector2D(2,2),Dark);
        return Layer;
    }
};

class SControlsOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SControlsOverlay) {} SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        SetVisibility(EVisibility::HitTestInvisible);
        TSharedRef<SVerticalBox> Rows=SNew(SVerticalBox);
        Rows->AddSlot().AutoHeight().Padding(0,0,0,16)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)
            [SNew(SBox).WidthOverride(4).HeightOverride(24)[SNew(SBorder).BorderImage(&AccentBrush)]]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,7,0)[SNew(SControllerGlyph)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([]{return GlistLabel(TEXT("Controls"));}).Font(FCoreStyle::GetDefaultFontStyle("Bold",16)).ColorAndOpacity(Ink)]
        ];
        AddRow(Rows,{TEXT("W"),TEXT("A"),TEXT("S"),TEXT("D")},TEXT("Move"));
        AddRow(Rows,{TEXT("Shift")},TEXT("Sprint"));
        AddRow(Rows,{TEXT("Ctrl")},TEXT("Crouch"),false);
        AddRow(Rows,{TEXT("Space")},TEXT("Jump"));
        AddRow(Rows,{TEXT("E")},TEXT("Interact"));
        AddRow(Rows,{TEXT("Q")},TEXT("Drop"),false);
        AddRow(Rows,{TEXT("V")},TEXT("Change view"));
        AddRow(Rows,{TEXT("1"),TEXT("2"),TEXT("3")},TEXT("Switch character"));
        AddRow(Rows,{TEXT("LMB")},TEXT("Attack (#3)"));
        AddRow(Rows,{TEXT("Tab")},TEXT("Objectives"),false);
        ChildSlot
        [SNew(SOverlay)
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(28,0,0,0)
            [SAssignNew(Panel,SBox).WidthOverride(284)
                [SNew(SOverlay)
                    +SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(5.f).CornerRadius(FVector4(9))]
                    +SOverlay::Slot()[SNew(SBorder).BorderImage(&PanelBrush).Padding(FMargin(17,15,17,16))[Rows]]]]

        ];
        Animate(1.f);
    }
    virtual void Tick(const FGeometry& Geometry,double Time,float Dt) override
    {
        SCompoundWidget::Tick(Geometry,Time,Dt);
        Progress=FMath::FInterpConstantTo(Progress,bShown?1.f:0.f,Dt,1.f/.26f);
        Animate(Progress);
    }
private:
    FSlateRoundedBoxBrush PanelBrush{FLinearColor(.018f,.018f,.015f,.81f),9.f};
    FSlateRoundedBoxBrush KeyBrush{FLinearColor(.035f,.035f,.03f,.25f),3.f,FLinearColor(.73f,.73f,.69f,.9f),1.f};
    FSlateRoundedBoxBrush AccentBrush{FLinearColor(.94f,.57f,.055f,1.f),1.f};
    FSlateRoundedBoxBrush DividerBrush{FLinearColor(.75f,.75f,.7f,.19f),0.f};
    TSharedPtr<SBox> Panel;
    bool bShown=true;
    float Progress=1.f;
    TSharedRef<SWidget> Key(const FString& Label,bool Active)
    {
        const float Width=Label.Len()==1?20.f:(Label==TEXT("Space")?66.f:54.f);
        return SNew(SBox).WidthOverride(Width).HeightOverride(23)
        [SNew(SBorder).BorderImage(&KeyBrush).Padding(0).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([Label]{return GlistLabel(*Label);}).Font(FCoreStyle::GetDefaultFontStyle("Regular",11)).ColorAndOpacity(Active?Ink:Muted)]];
    }
    void AddRow(TSharedRef<SVerticalBox> Rows,std::initializer_list<const TCHAR*> Keys,const TCHAR* Label,bool Active=true)
    {
        TSharedRef<SHorizontalBox> KeyGroup=SNew(SHorizontalBox);
        for(const TCHAR* K:Keys) KeyGroup->AddSlot().AutoWidth().Padding(0,0,3,0)[Key(K,Active)];
        Rows->AddSlot().AutoHeight()
        [SNew(SBox).HeightOverride(34)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(99)[KeyGroup]]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(STextBlock).Text_Lambda([Label]{return GlistLabel(Label);}).Font(FCoreStyle::GetDefaultFontStyle("Regular",13)).ColorAndOpacity(Active?FLinearColor(.71f,.71f,.68f,1):Muted)]]];
    }
    void Animate(float Value)
    {
        const float Ease=Value*Value*(3.f-2.f*Value);
        Panel->SetRenderTransform(FSlateRenderTransform(FVector2D(-324.f*(1.f-Ease),0)));
        Panel->SetRenderOpacity(Ease);
        Panel->SetVisibility(Value<=0.f?EVisibility::Hidden:EVisibility::HitTestInvisible);
    }
};
}

AGlistControlsHUD::AGlistControlsHUD()
{
    PrimaryActorTick.bCanEverTick=true;
    VitalsAtlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Prison/UI/Vitals/T_VitalsStableAtlas"),nullptr,LOAD_NoWarn|LOAD_Quiet);
}
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistVitalsMeterTest,"Glist.UI.HealthAndStaminaMeters",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistVitalsMeterTest::RunTest(const FString&)
{
    const SStaminaMeter::FArguments Defaults;
    TestFalse(TEXT("Default meter is stamina, never an uninitialized health flag"),Defaults._Health);
    auto* Atlas=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Prison/UI/Vitals/T_VitalsStableAtlas"));
    TestNotNull(TEXT("Stable texture artwork"),Atlas);
    auto Health=SNew(SStaminaMeter).Health(true).Atlas(Atlas);
    auto Stamina=SNew(SStaminaMeter).Atlas(Atlas);
    TestEqual(TEXT("Health row width"),Health->ComputeDesiredSize(1).X,430.);
    TestEqual(TEXT("Stamina bar is ten percent shorter, preserving icon spacing"),Stamina->ComputeDesiredSize(1).X-40,(Health->ComputeDesiredSize(1).X-40)*.9);
    auto Rows=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,20)[Health]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Stamina];
    FWidgetRenderer Renderer(false);
    auto* Surface=Renderer.DrawWidget(Rows,FVector2D(500,100));
    TArray<FColor> Pixels;
    if(!TestTrue(TEXT("Read rendered health and stamina preview"),Surface&&Surface->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)))return false;
    for(FColor& Pixel:Pixels)Pixel=Pixel.ReinterpretAsLinear().ToFColor(true);
    int32 RedPixels=0,IvoryPixels=0,StaminaEndPixels=0;
    for(int32 Y=47;Y<65;++Y)for(int32 X=330;X<390;++X)
    {
        const FColor P=Pixels[Y*500+X];
        if(P.A>80&&P.R>100&&P.G>80&&P.B>40&&FMath::Abs(int32(P.R)-P.G)<80)++StaminaEndPixels;
    }
    TestTrue(TEXT("Full stamina paint reaches the right end, rather than fading halfway"),StaminaEndPixels>80);
    const FColor Reserve=Pixels[53*500+403];
    TestTrue(TEXT("Stamina keeps a small translucent reserve beyond the full paint"),Reserve.A>10&&Reserve.A<65&&Reserve.R<90);
    for(FColor P:Pixels)
    {
        if(P.A>80&&P.R>70&&P.R>P.G*1.7f)++RedPixels;
        if(P.A>80&&P.R>100&&P.G>80&&P.B>40&&FMath::Abs(int32(P.R)-P.G)<80)++IvoryPixels;
    }
    TestTrue(TEXT("Red cracked ink actually rendered"),RedPixels>400);
    TestTrue(TEXT("Ivory cracked ink actually rendered"),IvoryPixels>250);
    TArray64<uint8> PNG;
    FImageUtils::PNGCompressImageArray(500,100,Pixels,PNG);
    TestTrue(TEXT("Save visual preview"),FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/TEXT("HealthStaminaPreview.png"))));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistBakeVitalsAtlas,"Glist.UI.BakeStableAtlas",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistBakeVitalsAtlas::RunTest(const FString&)
{
    TArray<FColor> Combined;Combined.SetNumZeroed(500*200);
    for(int32 Row=0;Row<2;++Row)
    {
        auto* Paint=LoadObject<UMaterialInterface>(nullptr,Row==0?TEXT("/Game/Prison/UI/Vitals/MI_CrackedHealth_v2"):TEXT("/Game/Prison/UI/Vitals/MI_CrackedStaminaFull"));
        if(!TestNotNull(TEXT("Source paint"),Paint))return false;
        auto Widget=SNew(SOverlay)+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8,8,0,0)
            [SNew(SBox).WidthOverride(Row==0?430:391).HeightOverride(24)[SNew(SStaminaMeter).Health(Row==0).Artwork(Paint).BakeAtlas(true)]];
        FWidgetRenderer Renderer(false);auto* Surface=Renderer.DrawWidget(Widget,FVector2D(500,100));
        TArray<FColor> Pixels;if(!Surface->GameThread_GetRenderTargetResource()->ReadPixels(Pixels))return false;
        for(int32 I=0;I<Pixels.Num();++I)Combined[Row*500*100+I]=Pixels[I].ReinterpretAsLinear().ToFColor(true);
    }
    TArray64<uint8> PNG;FImageUtils::PNGCompressImageArray(500,200,Combined,PNG);
    return TestTrue(TEXT("Export stable UI texture"),FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectDir()/TEXT("SourceAssets/PlayerVitals_StableAtlas.png"))));
}

#endif
void AGlistControlsHUD::AttachControls()
{
    APlayerController* PC=GetOwningPlayerController();
    if(ControlsWidget.IsValid()||!PC||!PC->IsLocalController()||!PC->GetLocalPlayer()||!PC->GetWorld()->GetGameViewport()) return;
    ControlsWidget=SNew(SControlsOverlay);
    PC->GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(PC->GetLocalPlayer(),ControlsWidget.ToSharedRef(),20);
    GateHintWidget=MakeGlistInteractionHint(PC);
    PC->GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(PC->GetLocalPlayer(),GateHintWidget.ToSharedRef(),21);
    StaminaWidget=SNew(SOverlay)
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28,0,0,30)
        [SNew(SBox).WidthOverride(430)[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,20)[SNew(SBox).HeightOverride(24)[SNew(SStaminaMeter).Player(PC).Health(true).Atlas(VitalsAtlas)]]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(391).HeightOverride(24)[SNew(SStaminaMeter).Player(PC).Health(false).Atlas(VitalsAtlas)]]]];
    PC->GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(PC->GetLocalPlayer(),StaminaWidget.ToSharedRef(),20);
    PullUpWidget = MakeGlistPullUpPrompt(PC);
    PC->GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(PC->GetLocalPlayer(), PullUpWidget.ToSharedRef(), 22);
}
void AGlistControlsHUD::Tick(float Dt)
{
    Super::Tick(Dt);
    AttachControls();
    const auto* PC=GetOwningPlayerController();
    if (!PC) return;
    const auto* User=Cast<AGlistCharacter>(PC->GetPawn());
    const bool Paused=User&&User->IsPauseMenuOpen();
    const auto* Settings=UGlistGameplaySettings::Get();
    const bool ControlsVisible=!Paused&&(!User||!User->GetPullUpBar())&&Settings->bHUD&&Settings->bTutorials;
    if(ControlsWidget.IsValid())ControlsWidget->SetVisibility(ControlsVisible?EVisibility::HitTestInvisible:EVisibility::Hidden);
    if(GateHintWidget.IsValid())GateHintWidget->SetVisibility(!Paused&&Settings->bHUD?EVisibility::HitTestInvisible:EVisibility::Hidden);
    if(StaminaWidget.IsValid())StaminaWidget->SetVisibility(User&&!Paused&&!User->IsGateKeypadOpen()&&Settings->bHUD?EVisibility::HitTestInvisible:EVisibility::Hidden);

}
void AGlistControlsHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* PC=GetOwningPlayerController();const auto* User=PC?Cast<AGlistCharacter>(PC->GetPawn()):nullptr;
    const auto* Settings=UGlistGameplaySettings::Get();
    if(Canvas&&User&&Settings->bHUD&&Settings->bCrosshair&&!User->IsPauseMenuOpen()&&!User->IsGateKeypadOpen()&&!User->GetPullUpBar())
        DrawRect(FLinearColor(.85f,.82f,.72f,.75f),Canvas->SizeX*.5f-1,Canvas->SizeY*.5f-1,2,2);
}
void AGlistControlsHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (PullUpWidget.IsValid())
    {
        if (APlayerController* PC = GetOwningPlayerController())
            if (PC->GetLocalPlayer() && PC->GetWorld()->GetGameViewport())
                PC->GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(PC->GetLocalPlayer(), PullUpWidget.ToSharedRef());
        PullUpWidget.Reset();
    }
    if(StaminaWidget.IsValid())
    {
        if(APlayerController* PC=GetOwningPlayerController())
            if(PC->GetLocalPlayer()&&PC->GetWorld()->GetGameViewport())PC->GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(PC->GetLocalPlayer(),StaminaWidget.ToSharedRef());
        StaminaWidget.Reset();
    }
    if(GateHintWidget.IsValid())
    {
        if(APlayerController* PC=GetOwningPlayerController())
            if(PC->GetLocalPlayer()&&PC->GetWorld()->GetGameViewport())PC->GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(PC->GetLocalPlayer(),GateHintWidget.ToSharedRef());
        GateHintWidget.Reset();
    }
    if(ControlsWidget.IsValid())
    {
        if(APlayerController* PC=GetOwningPlayerController())
            if(PC->GetLocalPlayer() && PC->GetWorld()->GetGameViewport())
                PC->GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(PC->GetLocalPlayer(),ControlsWidget.ToSharedRef());
        ControlsWidget.Reset();
    }
    Super::EndPlay(Reason);
}
