#include "GlistBilliards.h"
#include "GlistCharacter.h"
#include "GlistActionAudio.h"
#include "GlistLocalization.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"

namespace
{
int32 Group(int32 Number){return Number>0&&Number<8?1:Number>8?2:0;}
const FLinearColor Colors[]={FLinearColor::White,FLinearColor(.94,.65,.02),FLinearColor(.025,.12,.8),FLinearColor(.8,.025,.02),FLinearColor(.34,.035,.55),FLinearColor(.95,.22,.02),FLinearColor(.02,.38,.09),FLinearColor(.38,.025,.045),FLinearColor(.008,.008,.01)};
}
AGlistBilliards::AGlistBilliards()
{
 PrimaryActorTick.bCanEverTick=true;
 SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PoolFrame")));
 Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("PoolCamera"));Camera->SetupAttachment(GetRootComponent());Camera->ProjectionMode=ECameraProjectionMode::Orthographic;Camera->OrthoWidth=900;Camera->bAutoCalculateOrthoPlanes=false;Camera->bUpdateOrthoPlanes=false;Camera->bUseCameraHeightAsViewTarget=false;Camera->OrthoNearClipPlane=.1f;Camera->OrthoFarClipPlane=500;
 Camera->bOverrideAspectRatioAxisConstraint=true;Camera->AspectRatioAxisConstraint=AspectRatio_MaintainXFOV;
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));BallMesh=Sphere.Object;
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Prison/Materials/M_PoolBall"));BallMaterial=Surface.Object;
 for(int32 I=0;I<3;++I)
 {
  auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(I==0?TEXT("FloatingCue"):I==1?TEXT("AimGuide"):TEXT("ObjectGuide"));
  Part->SetupAttachment(GetRootComponent());Part->SetStaticMesh(Cylinder.Object);Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->SetCastShadow(false);Part->SetVisibility(false);
  if(I==0)Cue=Part;else if(I==1)Guide=Part;else ObjectGuide=Part;
 }
}
void AGlistBilliards::BeginPlay()
{
 Super::BeginPlay();if(!Table)return;
 AxisX=Table->GetComponentQuat().GetAxisX().GetSafeNormal2D();AxisY=Table->GetComponentQuat().GetAxisY().GetSafeNormal2D();
 PlaneOrigin=Table->Bounds.Origin;HalfSize={Table->GetStaticMesh()->GetBounds().BoxExtent.X*Table->GetComponentScale().X-22,Table->GetStaticMesh()->GetBounds().BoxExtent.Y*Table->GetComponentScale().Y-18};
 TArray<UStaticMeshComponent*> Authored;
 for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
 {
  auto* M=It->GetStaticMeshComponent();if(!M||!M->GetStaticMesh()||FVector::DistSquared2D(M->GetComponentLocation(),PlaneOrigin)>FMath::Square(250.f))continue;
  const FString Name=M->GetStaticMesh()->GetName();
  if(Name.Contains(TEXT("Soccer"))||Name.Contains(TEXT("Number_8_Pool_Ball")))Authored.Add(M);
  if(Name.Contains(TEXT("Wooden_Triangle")))Triangle=*It;
  if(Name.Contains(TEXT("Billiard_Cue")))OriginalCue=*It;
 }
 if(Authored.Num()!=16){UE_LOG(LogTemp,Warning,TEXT("GLIST_POOL_NOT_READY expected 16 balls, found %d"),Authored.Num());return;}
 FVector Rack=Triangle.IsValid()?Triangle->GetActorLocation():PlaneOrigin;
 Authored.Sort([&](const UStaticMeshComponent& A,const UStaticMeshComponent& B){return FVector::DistSquared2D(A.GetComponentLocation(),Rack)>FVector::DistSquared2D(B.GetComponentLocation(),Rack);});
 PlaneOrigin.Z=Authored[0]->GetComponentLocation().Z;
 Radius=FMath::Clamp(float(Authored[0]->Bounds.BoxExtent.GetMin()),5.f,7.f);
 auto* Sphere=BallMesh.Get();
 auto* Material=BallMaterial.Get();
 int32 Next=1;
 for(int32 I=0;I<Authored.Num();++I)
 {
  auto* M=Authored[I];FBall B;B.Number=I==0?0:M->GetStaticMesh()->GetName().Contains(TEXT("Number_8"))?8:Next++;
  if(Next==8)Next=9;
  B.Position=B.Start=Local(M->GetComponentLocation());B.Velocity=FVector2D::ZeroVector;B.Visual=M;Balls.Add(B);
  M->SetMobility(EComponentMobility::Movable);M->SetSimulatePhysics(false);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetStaticMesh(Sphere);M->SetWorldScale3D(FVector(Radius/50));
  if(Material)
  {
   auto* MID=UMaterialInstanceDynamic::Create(Material,this);MID->SetVectorParameterValue(TEXT("BallColor"),Colors[B.Number==0?0:B.Number==8?8:(B.Number-1)%8+1]);MID->SetScalarParameterValue(TEXT("Stripe"),B.Number>8?1.f:0.f);M->SetMaterial(0,MID);
  }
  if(B.Number)
  {
   auto* Number=NewObject<UTextRenderComponent>(M->GetOwner());M->GetOwner()->AddInstanceComponent(Number);Number->RegisterComponent();Number->AttachToComponent(M,FAttachmentTransformRules::KeepRelativeTransform);
   Number->SetRelativeLocation(FVector(0,0,50.5));Number->SetRelativeRotation(FRotator(90,0,0));Number->SetHorizontalAlignment(EHTA_Center);Number->SetVerticalAlignment(EVRTA_TextCenter);Number->SetWorldSize(38);Number->SetText(FText::AsNumber(B.Number));Number->SetTextRenderColor(B.Number==8?FColor::White:FColor::Black);Number->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  }
 }
 for(float X:{-1.f,1.f})for(float Y:{-1.f,1.f})Pockets.Add({X*HalfSize.X,Y*HalfSize.Y});
 Pockets.Add({0,-HalfSize.Y-1});Pockets.Add({0,HalfSize.Y+1});
 // Keep the owner's rack location, but put the eight in its legal centre and the apex toward the cue ball.
 const FVector2D RackCentre=Local(Rack),RackDirection=(RackCentre-Balls[0].Start).GetSafeNormal();
 const FVector2D Across(-RackDirection.Y,RackDirection.X);
 const int32 RackNumbers[]={1,9,2,10,8,3,11,4,12,5,6,13,7,14,15};
 int32 Slot=0;
 for(int32 Row=0;Row<5;++Row)for(int32 Column=0;Column<=Row;++Column)
 {
  const FVector2D Spot=RackCentre+RackDirection*((Row-2)*Radius*1.745)+Across*((Column-Row*.5)*Radius*2.015);
  for(auto& B:Balls)if(B.Number==RackNumbers[Slot]){B.Start=Spot;break;}++Slot;
 }
 Camera->SetWorldLocation(PlaneOrigin-AxisX*35+FVector(0,0,55));Camera->SetWorldRotation(FRotator(-90,AxisX.Rotation().Yaw,0));
 for(auto* Part:{Cue.Get(),Guide.Get(),ObjectGuide.Get()})if(Material)
 {
  auto* MID=UMaterialInstanceDynamic::Create(Material,this);MID->SetVectorParameterValue(TEXT("BallColor"),Part==Cue?FLinearColor(.32,.15,.035):FLinearColor(.7,.82,.67));Part->SetMaterial(0,MID);
 }
 Aim=FMath::RadiansToDegrees(FMath::Atan2(-Balls[0].Position.Y,-Balls[0].Position.X));
 Notice=GlistText(TEXT("American pool · eight-ball"),TEXT("Американский пул · восьмёрка"));
 UE_LOG(LogTemp,Display,TEXT("GLIST_POOL_READY balls=%d radius=%.2f cloth=%.1fx%.1f"),Balls.Num(),Radius,HalfSize.X*2,HalfSize.Y*2);
}
bool AGlistBilliards::CanPlay(AGlistCharacter* C) const
{
 if(!C||Balls.Num()!=16||Player.IsValid()||C->GetPullUpBar()||C->IsSleeping()||C->IsSeated())return false;
 const FVector2D P=Local(C->GetActorLocation());
 const FVector2D Edge(FMath::Max(0.,FMath::Abs(P.X)-HalfSize.X),FMath::Max(0.,FMath::Abs(P.Y)-HalfSize.Y));
 if(Edge.SizeSquared()>FMath::Square(110.)||FMath::Abs(C->GetActorLocation().Z-PlaneOrigin.Z)>170)return false;
 FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(PoolReach),false,C);Query.AddIgnoredActor(this);
 return !GetWorld()->LineTraceSingleByChannel(Hit,C->GetActorLocation()+FVector(0,0,35),PlaneOrigin+FVector(0,0,20),ECC_Visibility,Query)||Hit.GetActor()==Table->GetOwner();
}
void AGlistBilliards::Play(AGlistCharacter* C)
{
 if(!CanPlay(C))return;auto* PC=Cast<APlayerController>(C->GetController());if(!PC||!PC->IsLocalController())return;
 Player=C;if(!bStarted){Restart();bStarted=true;}
 bPlayerWasHidden=PC->HiddenActors.Contains(C);PC->HiddenActors.AddUnique(C);
 int32 Width=1920,Height=1080;PC->GetViewportSize(Width,Height);Camera->OrthoWidth=540.f*FMath::Max(1,Width)/FMath::Max(1,Height);
 PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);PC->SetViewTargetWithBlend(this,.4f);EnableInput(PC);InputComponent->Priority=20;InputComponent->bBlockInput=true;
 InputComponent->ClearActionBindings();InputComponent->AxisBindings.Reset();InputComponent->KeyBindings.Reset();
 InputComponent->BindAxisKey(EKeys::MouseX,this,&AGlistBilliards::Look);InputComponent->BindAxisKey(EKeys::MouseY,this,&AGlistBilliards::AdjustPower);
 InputComponent->BindAxisKey(EKeys::W,this,&AGlistBilliards::PlaceForward);InputComponent->BindAxisKey(EKeys::S,this,&AGlistBilliards::PlaceForward);
 InputComponent->BindAxisKey(EKeys::A,this,&AGlistBilliards::PlaceSide);InputComponent->BindAxisKey(EKeys::D,this,&AGlistBilliards::PlaceSide);
 InputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AGlistBilliards::BeginCharge);InputComponent->BindKey(EKeys::LeftMouseButton,IE_Released,this,&AGlistBilliards::ReleaseCharge);
 InputComponent->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AGlistBilliards::ReleaseCharge);
 InputComponent->BindKey(EKeys::MouseScrollUp,IE_Pressed,this,&AGlistBilliards::PowerUp);InputComponent->BindKey(EKeys::MouseScrollDown,IE_Pressed,this,&AGlistBilliards::PowerDown);
 InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&AGlistBilliards::Leave);InputComponent->BindKey(EKeys::E,IE_Pressed,this,&AGlistBilliards::Leave);InputComponent->BindKey(EKeys::R,IE_Pressed,this,&AGlistBilliards::Restart);
 if(Triangle.IsValid())Triangle->SetActorHiddenInGame(true);if(OriginalCue.IsValid())OriginalCue->SetActorHiddenInGame(true);
 HUD=SNew(SOverlay)+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(25,0,25,35)
 [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.015,.02,.018,.88)).Padding(22)
 [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this]{return FText::FromString(Caption());}).Font(FCoreStyle::GetDefaultFontStyle("Bold",20)).ColorAndOpacity(FLinearColor(.92,.83,.57)).Justification(ETextJustify::Center)]
 +SVerticalBox::Slot().AutoHeight().Padding(0,9)[SNew(STextBlock).Text_Lambda([this]{return FText::FromString(Notice);}).Font(FCoreStyle::GetDefaultFontStyle("Regular",15)).ColorAndOpacity(FLinearColor(.95,.95,.9)).Justification(ETextJustify::Center)]
 +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this]{return FText::FromString(Instructions());}).Font(FCoreStyle::GetDefaultFontStyle("Regular",13)).ColorAndOpacity(FLinearColor(.72,.76,.72)).Justification(ETextJustify::Center)]]];
 if(GEngine&&GEngine->GameViewport)GEngine->GameViewport->AddViewportWidgetContent(HUD.ToSharedRef(),25);
}
void AGlistBilliards::Leave()
{
 if(auto* C=Player.Get())if(auto* PC=Cast<APlayerController>(C->GetController()))
 {DisableInput(PC);if(!bPlayerWasHidden)PC->HiddenActors.Remove(C);PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);PC->SetViewTargetWithBlend(C,.35f);}
 Player.Reset();bCharging=false;Cue->SetVisibility(false);Guide->SetVisibility(false);ObjectGuide->SetVisibility(false);
 if(OriginalCue.IsValid())OriginalCue->SetActorHiddenInGame(false);
 if(HUD.IsValid()&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(HUD.ToSharedRef());HUD.Reset();
}
void AGlistBilliards::EndPlay(const EEndPlayReason::Type Reason){Leave();Super::EndPlay(Reason);}
void AGlistBilliards::Restart()
{
 for(auto& B:Balls){B.Position=B.Start;B.Velocity=FVector2D::ZeroVector;B.Pocketed=false;B.Sink=0;if(B.Visual.IsValid())B.Visual->SetVisibility(true,true);}
 Scores[0]=Scores[1]=Groups[0]=Groups[1]=0;Turn=0;Winner=-1;FirstContact=-1;bMoving=false;bBallInHand=false;bBreak=true;Accumulator=QuietTime=0;ShotPots.Reset();RailContacts.Reset();
 Notice=GlistText(TEXT("Your break. Hold the left mouse button to charge."),TEXT("Твой разбой. Зажми ЛКМ для силы удара."));
}
void AGlistBilliards::Look(float V){if(!bMoving&&Turn==0&&Winner<0&&!bBallInHand)Aim=FMath::UnwindDegrees(Aim+V*.35f);}
void AGlistBilliards::AdjustPower(float V){if(!bMoving&&!bCharging&&Turn==0&&!bBallInHand)Power=FMath::Clamp(Power+V*.004f,.08f,1.f);}
void AGlistBilliards::PowerUp(){Power=FMath::Min(1.f,Power+.05f);}void AGlistBilliards::PowerDown(){Power=FMath::Max(.08f,Power-.05f);}
void AGlistBilliards::BeginCharge(){if(!bMoving&&Turn==0&&Winner<0&&!bBallInHand){bCharging=true;Charge=0;}}
void AGlistBilliards::ReleaseCharge()
{
 if(bBallInHand){if(PlacementValid(Balls[0].Position)){bBallInHand=false;Notice=GlistText(TEXT("Aim your shot"),TEXT("Выбери направление удара"));}return;}
 if(Turn!=0)return;const float Strength=bCharging?FMath::Clamp(Charge,.08f,1.f):Power;bCharging=false;Strike(Aim,Strength);
}
void AGlistBilliards::PlaceForward(float V)
{
 if(!bBallInHand||Turn||!Player.IsValid())return;auto* PC=Cast<APlayerController>(Player->GetController());if(!PC)return;
 const float Sign=PC->IsInputKeyDown(EKeys::W)?1.f:PC->IsInputKeyDown(EKeys::S)?-1.f:0.f;
 FVector2D P=Balls[0].Position+FVector2D(Sign*V*GetWorld()->GetDeltaSeconds()*75,0);if(PlacementValid(P))Balls[0].Position=P;
}
void AGlistBilliards::PlaceSide(float V)
{
 if(!bBallInHand||Turn||!Player.IsValid())return;auto* PC=Cast<APlayerController>(Player->GetController());if(!PC)return;
 const float Sign=PC->IsInputKeyDown(EKeys::D)?1.f:PC->IsInputKeyDown(EKeys::A)?-1.f:0.f;
 FVector2D P=Balls[0].Position+FVector2D(0,Sign*V*GetWorld()->GetDeltaSeconds()*75);if(PlacementValid(P))Balls[0].Position=P;
}
void AGlistBilliards::Strike(float Degrees,float Strength)
{
 if(Balls.Num()!=16||bMoving||Winner>=0||!FMath::IsFinite(Degrees)||!FMath::IsFinite(Strength))return;
 if(Balls[0].Pocketed)PutCueBack();
 const float R=FMath::DegreesToRadians(Degrees);Balls[0].Velocity=FVector2D(FMath::Cos(R),FMath::Sin(R))*FMath::Lerp(85.f,650.f,FMath::Clamp(Strength,0.f,1.f));
 bMoving=true;bFoul=false;bRailAfter=false;bBallInHand=false;FirstContact=-1;ShotPots.Reset();RailContacts.Reset();QuietTime=0;BotWait=0;Sound(TEXT("PoolCue"),Balls[0].Position,.23f);
}
void AGlistBilliards::Sound(FName Name,const FVector2D& P,float Gain)
{GlistAudio::Play(GetWorld(),Name,World(P),Gain,FMath::FRandRange(.96f,1.04f));}
void AGlistBilliards::Step(float Dt)
{
 constexpr double Friction=22.;
 for(int32 I=0;I<Balls.Num();++I)
 {
  auto& B=Balls[I];if(B.Pocketed)continue;
  B.Position+=B.Velocity*Dt;const double Speed=B.Velocity.Size();B.Velocity=Speed>0?B.Velocity*(FMath::Max(0.,Speed-Friction*Dt)/Speed):FVector2D::ZeroVector;
  bool Pot=false;for(const FVector2D& P:Pockets)if(FVector2D::Distance(B.Position,P)<Radius*1.7){Pot=true;break;}
  if(Pot)
  {
   B.Pocketed=true;B.Velocity=FVector2D::ZeroVector;ShotPots.Add(B.Number);if(I==0)bFoul=true;Sound(TEXT("PoolPocket"),B.Position,.22f);continue;
  }
  bool Rail=false;
  for(int32 Axis=0;Axis<2;++Axis)
  {
   double& Position=Axis?B.Position.Y:B.Position.X;double& Velocity=Axis?B.Velocity.Y:B.Velocity.X;const double Edge=(Axis?HalfSize.Y:HalfSize.X)-Radius;
   if(FMath::Abs(Position)>Edge)
   {
    if(Position*Velocity>0){Velocity*=-.82;Rail=true;}
    Position=FMath::Clamp(Position,-Edge,Edge);
   }
  }
  if(Rail){RailContacts.Add(I);if(FirstContact>=0)bRailAfter=true;if(Clock-LastContact>.045f){Sound(TEXT("PoolRail"),B.Position,.12f);LastContact=Clock;}}
 }
 for(int32 I=0;I<Balls.Num();++I)for(int32 J=I+1;J<Balls.Num();++J)
 {
  auto& A=Balls[I];auto& B=Balls[J];if(A.Pocketed||B.Pocketed)continue;
  const FVector2D Delta=B.Position-A.Position;const double Distance=Delta.Size();if(Distance>=Radius*2)continue;
  const FVector2D Normal=Distance>.0001?Delta/Distance:FVector2D(1,0);
  const double Correction=(Radius*2-Distance)*.5+.0001;A.Position-=Normal*Correction;B.Position+=Normal*Correction;
  const double Approach=FVector2D::DotProduct(A.Velocity-B.Velocity,Normal);if(Approach<=0)continue;
  const FVector2D Impulse=Normal*(Approach*.98);A.Velocity-=Impulse;B.Velocity+=Impulse;
  if(I==0&&FirstContact<0)FirstContact=B.Number;
  if(Approach>15&&Clock-LastContact>.035f){Sound(TEXT("PoolBall"),(A.Position+B.Position)*.5,FMath::Clamp(float(Approach/1300),.06f,.25f));LastContact=Clock;}
 }
}
bool AGlistBilliards::HasGroup(int32 Side) const
{for(const auto& B:Balls)if(!B.Pocketed&&Group(B.Number)==Groups[Side])return true;return false;}
bool AGlistBilliards::LegalTarget(int32 Number) const
{return Groups[Turn]==0?Number!=8&&Number>0:HasGroup(Turn)?Group(Number)==Groups[Turn]:Number==8;}
bool AGlistBilliards::PlacementValid(const FVector2D& P) const
{
 if(FMath::Abs(P.X)>HalfSize.X-Radius*2||FMath::Abs(P.Y)>HalfSize.Y-Radius*2)return false;
 for(int32 I=1;I<Balls.Num();++I)if(!Balls[I].Pocketed&&FVector2D::Distance(P,Balls[I].Position)<Radius*2.15)return false;
 for(const auto& Pocket:Pockets)if(FVector2D::Distance(P,Pocket)<Radius*2)return false;return true;
}
void AGlistBilliards::PutCueBack()
{
 auto& CueBall=Balls[0];CueBall.Pocketed=false;CueBall.Sink=0;CueBall.Velocity=FVector2D::ZeroVector;
 for(float X=-HalfSize.X*.65f;X<HalfSize.X*.8f;X+=Radius*2.3f)for(float Y=0;Y<HalfSize.Y*.85;Y+=Radius*2.3f)
  if(PlacementValid({X,Y})){CueBall.Position={X,Y};return;}
 CueBall.Position=CueBall.Start;
}
void AGlistBilliards::ResolveShot()
{
 bMoving=false;
 // Validate the first object contact against the group BEFORE removing this shot's balls.
 bool HadOwn=false;for(const auto& B:Balls)if(Group(B.Number)==Groups[Turn]&&(!B.Pocketed||ShotPots.Contains(B.Number)))HadOwn=true;
 const bool CorrectFirst=FirstContact>0&&(Groups[Turn]==0?FirstContact!=8:HadOwn?Group(FirstContact)==Groups[Turn]:FirstContact==8);
 bFoul|=!CorrectFirst||(!bRailAfter&&ShotPots.Num()==0);
 if(bBreak&&!ShotPots.Num()&&RailContacts.Num()<4)bFoul=true;
 if(ShotPots.Contains(8))
 {
  if(bBreak)
  {for(auto& B:Balls)if(B.Number==8){B.Sink=0;B.Position=B.Start;for(int32 I=0;I<60&&!PlacementValid(B.Position);++I)B.Position.X+=Radius*.35;B.Pocketed=false;}}
  else{Winner=!bFoul&&Groups[Turn]!=0&&!HadOwn?Turn:1-Turn;Notice=Winner==0?GlistText(TEXT("You win! R — new game"),TEXT("Ты победил! R — новая игра")):GlistText(TEXT("Bot wins. R — new game"),TEXT("Бот победил. R — новая игра"));return;}
 }
 bool KeepTurn=false;
 if(!bFoul)
 {
  for(int32 Number:ShotPots)if(Group(Number))
  {
   if(Groups[Turn]==0&&!bBreak){Groups[Turn]=Group(Number);Groups[1-Turn]=3-Groups[Turn];}
   const int32 ScoringSide=Groups[Turn]==0||Group(Number)==Groups[Turn]?Turn:1-Turn;++Scores[ScoringSide];if(ScoringSide==Turn)KeepTurn=true;
  }
 }
 bBreak=false;if(bFoul||!KeepTurn)Turn=1-Turn;
 if(Balls[0].Pocketed||bFoul){PutCueBack();bBallInHand=true;}
 Notice=bFoul?GlistText(TEXT("Foul — ball in hand"),TEXT("Фол — шар с руки")):Turn==0?GlistText(TEXT("Your turn"),TEXT("Твой ход")):GlistText(TEXT("Bot is aiming…"),TEXT("Бот прицеливается…"));
 BotWait=.9f;
}
bool AGlistBilliards::ClearPath(const FVector2D& From,const FVector2D& To,int32 IgnoreA,int32 IgnoreB) const
{
 const FVector2D Delta=To-From;const double Length=Delta.SizeSquared();
 for(int32 I=0;I<Balls.Num();++I)
 {
  if(I==IgnoreA||I==IgnoreB||Balls[I].Pocketed)continue;
  const double T=Length>.001?FMath::Clamp(FVector2D::DotProduct(Balls[I].Position-From,Delta)/Length,0.,1.):0.;
  if(FVector2D::Distance(Balls[I].Position,From+Delta*T)<Radius*2.05)return false;
 }return true;
}
void AGlistBilliards::BotShoot()
{
 if(Balls.Num()!=16)return;bBallInHand=false;
 double Best=-1;FVector2D Direction(1,0);float Strength=.55f;
 for(int32 I=1;I<Balls.Num();++I)
 {
  const auto& B=Balls[I];if(B.Pocketed||!LegalTarget(B.Number))continue;
  for(const auto& Pocket:Pockets)
  {
   const FVector2D Pot=(Pocket-B.Position).GetSafeNormal();const FVector2D Ghost=B.Position-Pot*Radius*2.02;
   const FVector2D AimDirection=(Ghost-Balls[0].Position).GetSafeNormal();
   const double Alignment=FVector2D::DotProduct(AimDirection,Pot);
   if(Alignment<.25||!ClearPath(Balls[0].Position,Ghost,0,I)||!ClearPath(B.Position,Pocket,0,I))continue;
   const double Travel=FVector2D::Distance(Balls[0].Position,Ghost)+FVector2D::Distance(B.Position,Pocket)/Alignment;
   const double Rating=Alignment/(Travel+30);if(Rating>Best){Best=Rating;Direction=AimDirection;Strength=FMath::Clamp(float((FMath::Sqrt(44*(Travel+85))-85)/565),.14f,.8f);}
  }
 }
 if(Best<0)for(int32 I=1;I<Balls.Num();++I)if(!Balls[I].Pocketed&&LegalTarget(Balls[I].Number))
 {Direction=(Balls[I].Position-Balls[0].Position).GetSafeNormal();Strength=bBreak?.95f:.48f;break;}
 const float Angle=FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X))+FMath::FRandRange(-.65f,.65f);Strike(Angle,Strength);
}
void AGlistBilliards::Tick(float Dt)
{
 Super::Tick(Dt);if(Balls.Num()!=16)return;Dt=FMath::Clamp(Dt,0.f,.1f);Clock+=Dt;
 if(bMoving)
 {
  Accumulator=FMath::Min(Accumulator+Dt,.2f);while(Accumulator>=1.f/240){Step(1.f/240);Accumulator-=1.f/240;}
  bool Moving=false;for(const auto& B:Balls)if(!B.Pocketed&&B.Velocity.SizeSquared()>1)Moving=true;
  QuietTime=Moving?0:QuietTime+Dt;if(QuietTime>.3f)ResolveShot();
 }
 else if(Player.IsValid()&&Turn==1&&Winner<0){BotWait-=Dt;if(BotWait<=0)BotShoot();}
 if(bCharging){Charge=FMath::Min(1.f,Charge+Dt*.65f);Power=FMath::Max(.08f,Charge);}
 UpdateVisuals(Dt);
}
void AGlistBilliards::UpdateVisuals(float Dt)
{
 for(auto& B:Balls)if(auto* M=B.Visual.Get())
 {
  if(B.Pocketed)B.Sink=FMath::Min(1.f,B.Sink+Dt*3.f);
  M->SetVisibility(!B.Pocketed||B.Sink<1,true);M->SetWorldLocation(World(B.Position)-FVector(0,0,B.Sink*25));
  if(!B.Velocity.IsNearlyZero())M->AddWorldRotation(FQuat(FVector::CrossProduct(FVector::UpVector,AxisX*B.Velocity.X+AxisY*B.Velocity.Y).GetSafeNormal(),B.Velocity.Size()*Dt/Radius));
 }
 const bool Visible=Player.IsValid()&&!bMoving&&Turn==0&&Winner<0&&!bBallInHand;Cue->SetVisibility(Visible);Guide->SetVisibility(Visible);ObjectGuide->SetVisibility(false);if(!Visible)return;
 const double R=FMath::DegreesToRadians(Aim);const FVector2D D(FMath::Cos(R),FMath::Sin(R));const FVector WorldD=AxisX*D.X+AxisY*D.Y;
 double Travel=1000;int32 Hit=-1;
 for(int32 I=1;I<Balls.Num();++I)if(!Balls[I].Pocketed)
 {
  const FVector2D Offset=Balls[I].Position-Balls[0].Position;const double Along=FVector2D::DotProduct(Offset,D);const double Perp=Offset.SizeSquared()-Along*Along;
  if(Along>0&&Perp<Radius*Radius*4){const double T=Along-FMath::Sqrt(Radius*Radius*4-Perp);if(T>0&&T<Travel){Travel=T;Hit=I;}}
 }
 for(int32 I=0;I<2;++I){const double V=I?D.Y:D.X;if(FMath::Abs(V)>.001){const double Edge=(V>0?1:-1)*((I?HalfSize.Y:HalfSize.X)-Radius);const double T=(Edge-(I?Balls[0].Position.Y:Balls[0].Position.X))/V;if(T>0&&T<Travel){Travel=T;Hit=-1;}}}
 auto Line=[&](UStaticMeshComponent* M,FVector A,FVector B,float Width){const auto Delta=B-A;M->SetWorldLocation((A+B)*.5);M->SetWorldRotation(FRotationMatrix::MakeFromZ(Delta).Rotator());M->SetWorldScale3D(FVector(Width,Width,Delta.Size()/100));};
 Line(Guide,World(Balls[0].Position)+FVector(0,0,.4),World(Balls[0].Position+D*Travel)+FVector(0,0,.4),.006f);
 if(Hit>=0){ObjectGuide->SetVisibility(true);const FVector2D Impact=Balls[0].Position+D*Travel;const FVector2D N=(Balls[Hit].Position-Impact).GetSafeNormal();Line(ObjectGuide,World(Balls[Hit].Position),World(Balls[Hit].Position+N*32),.005f);}
 const FVector Tip=World(Balls[0].Position)-WorldD*(Radius+2+Power*12)+FVector(0,0,1.5);
 Line(Cue,Tip-WorldD*125,Tip,.018f);
}
FString AGlistBilliards::Caption() const
{
 auto Label=[&](int32 Side){return Groups[Side]==1?GlistText(TEXT("solids"),TEXT("сплошные")):Groups[Side]==2?GlistText(TEXT("stripes"),TEXT("полосатые")):GlistText(TEXT("open table"),TEXT("стол открыт"));};
 return FString::Printf(TEXT("%s (%s)  %d : %d  %s (%s)"),*GlistText(TEXT("YOU"),TEXT("ТЫ")),*Label(0),Scores[0],Scores[1],*GlistText(TEXT("BOT"),TEXT("БОТ")),*Label(1));
}
FString AGlistBilliards::Instructions() const
{
 if(bBallInHand&&Turn==0)return GlistText(TEXT("WASD — place cue ball    LMB / Space — confirm    E / Esc — leave"),TEXT("WASD — поставить биток    ЛКМ / Пробел — подтвердить    E / Esc — выйти"));
 return FString::Printf(TEXT("%s   %d%%\n%s"),*GlistText(TEXT("Power"),TEXT("Сила")),FMath::RoundToInt(Power*100),*GlistText(TEXT("Mouse — aim · wheel — power · hold/release LMB — shoot · Space — shoot · R — new game · E / Esc — leave"),TEXT("Мышь — прицел · колесо — сила · зажать и отпустить ЛКМ — удар · Пробел — удар · R — новая игра · E / Esc — выйти")));
}
