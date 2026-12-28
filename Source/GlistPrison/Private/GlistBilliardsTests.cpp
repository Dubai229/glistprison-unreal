#if WITH_DEV_AUTOMATION_TESTS
#include "GlistBilliards.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistPoolPhysicsTest,"Glist.Pool.PhysicsAndRules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistPoolPhysicsTest::RunTest(const FString&)
{
 UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);
 auto* P=W->SpawnActor<AGlistBilliards>();
 auto Reset=[&]
 {
  P->Balls.Reset();P->ShotPots.Reset();P->RailContacts.Reset();P->Pockets={{180,90},{-180,-90}};P->Radius=6;P->HalfSize={180,90};P->Turn=0;P->Groups[0]=1;P->Groups[1]=2;P->Winner=-1;P->Scores[0]=P->Scores[1]=0;P->bFoul=false;P->bRailAfter=true;P->bBreak=false;P->FirstContact=-1;
  for(int32 I=0;I<16;++I){AGlistBilliards::FBall B;B.Number=I;B.Start=B.Position={-100.+I*13,0};B.Velocity=FVector2D::ZeroVector;B.Pocketed=I>1;P->Balls.Add(B);}
 };
 Reset();P->Balls[0].Position={-11.9,0};P->Balls[1].Position={0,0};P->Balls[0].Velocity={200,0};P->Step(1.f/240);
 TestTrue(TEXT("A head-on cue contact transfers momentum"),P->Balls[1].Velocity.X>190&&P->Balls[0].Velocity.X<6);
 TestEqual(TEXT("First contact records the object ball"),P->FirstContact,1);
 TestTrue(TEXT("Overlap is resolved"),FVector2D::Distance(P->Balls[0].Position,P->Balls[1].Position)>=11.99);
 Reset();P->Balls[0].Position={173.9,0};P->Balls[0].Velocity={200,0};P->Step(.01f);
 TestTrue(TEXT("Cushion reflects the ball with energy loss"),P->Balls[0].Velocity.X<0&&P->Balls[0].Velocity.Size()<200);
 Reset();P->Balls[1].Position={176,86};P->Step(.01f);TestTrue(TEXT("A pocket captures a ball rather than bouncing it"),P->Balls[1].Pocketed&&P->ShotPots.Contains(1));
 Reset();P->FirstContact=1;P->Balls[1].Pocketed=true;P->ShotPots={1};P->ResolveShot();
 TestEqual(TEXT("Legal own pot keeps the turn"),P->Turn,0);TestEqual(TEXT("Legal pot adds a point"),P->Scores[0],1);
 Reset();P->FirstContact=9;P->ResolveShot();TestEqual(TEXT("Wrong first group changes turn"),P->Turn,1);TestTrue(TEXT("Foul grants ball in hand"),P->bBallInHand);
 Reset();P->FirstContact=1;P->bFoul=true;P->Balls[0].Pocketed=true;P->ResolveShot();TestFalse(TEXT("Scratch respots cue ball"),P->Balls[0].Pocketed);
 Reset();P->FirstContact=8;P->ShotPots={8};P->ResolveShot();TestEqual(TEXT("Early eight loses"),P->Winner,1);
 Reset();P->Balls[1].Pocketed=true;P->FirstContact=8;P->ShotPots={8};P->ResolveShot();TestEqual(TEXT("Eight after clearing group wins"),P->Winner,0);
 Reset();P->Groups[0]=P->Groups[1]=0;P->FirstContact=1;P->ShotPots={1};P->Balls[1].Pocketed=true;P->ResolveShot();TestEqual(TEXT("First legal pot assigns solids"),P->Groups[0],1);TestEqual(TEXT("Opponent receives stripes"),P->Groups[1],2);
 W->DestroyWorld(false);return true;
}
#endif
