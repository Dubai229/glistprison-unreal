#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlistBilliards.generated.h"
class UStaticMeshComponent;
class UCameraComponent;
class AGlistCharacter;
class SWidget;
class UStaticMesh;
class UMaterialInterface;

/** Local American eight-ball against a bot. Fixed-step planar ball dynamics, authored table placement. */
UCLASS()
class GLISTPRISON_API AGlistBilliards : public AActor
{
 GENERATED_BODY()
public:
 AGlistBilliards();
 virtual void BeginPlay() override;
 virtual void Tick(float Dt) override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 UPROPERTY(BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Table;
 UFUNCTION(BlueprintCallable) bool CanPlay(AGlistCharacter* Character) const;
 UFUNCTION(BlueprintCallable) void Play(AGlistCharacter* Character);
 UFUNCTION(BlueprintCallable) void Leave();
 UFUNCTION(BlueprintCallable) void Strike(float Degrees,float Strength);
 UFUNCTION(BlueprintCallable) void Restart();
 UFUNCTION(BlueprintPure) bool IsMoving() const { return bMoving; }
 UFUNCTION(BlueprintPure) int32 GetScore(int32 Side) const { return Scores[FMath::Clamp(Side,0,1)]; }
 UFUNCTION(BlueprintPure) int32 GetTurn() const { return Turn; }
 UFUNCTION(BlueprintPure) bool IsPlaying() const { return Player.IsValid(); }
 FString Caption() const;
 FString Instructions() const;
private:
 friend class FGlistPoolPhysicsTest;
 struct FBall
 {
  FVector2D Position,Velocity,Start;int32 Number=0;bool Pocketed=false;float Sink=0;
  TWeakObjectPtr<UStaticMeshComponent> Visual;
 };
 TArray<FBall> Balls;
 TArray<FVector2D> Pockets;
 TArray<int32> ShotPots;
 TSet<int32> RailContacts;
 TWeakObjectPtr<AGlistCharacter> Player;
 TWeakObjectPtr<AActor> Triangle,OriginalCue;
 UPROPERTY() TObjectPtr<UCameraComponent> Camera;
 UPROPERTY() TObjectPtr<UStaticMesh> BallMesh;
 UPROPERTY() TObjectPtr<UMaterialInterface> BallMaterial;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Cue;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Guide;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> ObjectGuide;
 TSharedPtr<SWidget> HUD;
 FVector PlaneOrigin=FVector::ZeroVector,AxisX=FVector::ForwardVector,AxisY=FVector::RightVector;
 FVector2D HalfSize=FVector2D(180,90);
 float Radius=6.4f,Aim=0,Power=.5f,Accumulator=0,Charge=0,BotWait=0,QuietTime=0,LastContact=-1,Clock=0;
 int32 Scores[2]={0,0},Groups[2]={0,0},Turn=0,FirstContact=-1,Winner=-1;
 bool bMoving=false,bCharging=false,bBallInHand=false,bBreak=true,bStarted=false,bFoul=false,bRailAfter=false;
 bool bPlayerWasHidden=false;
 const TCHAR* Notice = nullptr;
 void Step(float Dt);
 void ResolveShot();
 void BotShoot();
 void UpdateVisuals(float Dt);
 void BeginCharge();void ReleaseCharge();void Look(float V);void AdjustPower(float V);
 void PowerUp();void PowerDown();void PlaceForward(float V);void PlaceSide(float V);
 bool PlacementValid(const FVector2D& P) const;
 bool ClearPath(const FVector2D& From,const FVector2D& To,int32 IgnoreA,int32 IgnoreB) const;
 bool HasGroup(int32 Side) const;
 bool LegalTarget(int32 Number) const;
 void PutCueBack();
 FVector World(const FVector2D& P) const { return PlaneOrigin+AxisX*P.X+AxisY*P.Y; }
 FVector2D Local(const FVector& P) const { auto D=P-PlaneOrigin;return {FVector::DotProduct(D,AxisX),FVector::DotProduct(D,AxisY)}; }
 void Sound(FName Name,const FVector2D& P,float Gain);
};
