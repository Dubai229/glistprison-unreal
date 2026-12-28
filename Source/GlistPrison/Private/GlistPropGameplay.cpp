#include "GlistPropGameplay.h"
#include "GlistBilliards.h"
#include "GlistActionAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "GameFramework/Pawn.h"

AGlistPropGameplay::AGlistPropGameplay(){PrimaryActorTick.bCanEverTick=false;}
void AGlistPropGameplay::BeginPlay()
{
 Super::BeginPlay();
 int32 Count=0;
 for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
 {
  auto* Mesh=It->GetStaticMeshComponent();if(!Mesh||!Mesh->GetStaticMesh())continue;
  const FString Name=Mesh->GetStaticMesh()->GetPathName().ToLower();
  if(Name.Contains(TEXT("vintage_billiards_table")))
  {
   const FTransform Frame(It->GetActorRotation(),It->GetActorLocation());
   auto* Pool=GetWorld()->SpawnActorDeferred<AGlistBilliards>(AGlistBilliards::StaticClass(),Frame);
   Pool->Table=Mesh;Pool->FinishSpawning(Frame);continue;
  }
  const bool Book=(Name.Contains(TEXT("book"))||Name.Contains(TEXT("volumes"))||Name.Contains(TEXT("classics")))&&!Name.Contains(TEXT("shelf"));
  const bool Metal=Name.Contains(TEXT("trash"))||Name.Contains(TEXT("ashtray"))||Name.Contains(TEXT("dustbin"))||Name.Contains(TEXT("sm_bin"));
  const bool Ceramic=Name.Contains(TEXT("mug"))||Name.Contains(TEXT("bowl"))||Name.Contains(TEXT("plate"))||Name.Contains(TEXT("bottle"));
  const bool Loose=Name.Contains(TEXT("basket"))||Name.Contains(TEXT("bucket"))||Name.Contains(TEXT("crate"));
  const bool Existing=Mesh->IsSimulatingPhysics();
  if(!Book&&!Metal&&!Ceramic&&!Loose&&!Existing)continue;
  const FBox Bounds=Mesh->Bounds.GetBox();const FVector Extent=Bounds.GetExtent();
  if(!Existing&&(Extent.GetMax()>85||Extent.GetMin()<.25||Name.Contains(TEXT("cabinet"))))continue;
  UPrimitiveComponent* Body=Mesh;
  if(!Existing)
  {
   // A simple per-instance body avoids changing a shared mesh's collision or the saved level.
   auto* Box=NewObject<UBoxComponent>(*It,TEXT("LoosePropBody"));
   const FTransform Visual=Mesh->GetComponentTransform();
   Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Box->SetMobility(EComponentMobility::Movable);Box->SetBoxExtent(Extent*.96);
   It->AddInstanceComponent(Box);Box->RegisterComponent();Box->SetWorldLocation(Bounds.GetCenter());
   It->SetRootComponent(Box);Mesh->AttachToComponent(Box,FAttachmentTransformRules::KeepWorldTransform);Mesh->SetWorldTransform(Visual);
   Box->SetCollisionProfileName(TEXT("PhysicsActor"));Box->SetUseCCD(true);
   auto* Material=NewObject<UPhysicalMaterial>(Box);Material->Friction=Book?.65f:.4f;Material->Restitution=Ceramic?.12f:.08f;
   Box->SetPhysMaterialOverride(Material);Box->SetMassOverrideInKg(NAME_None,Book?FMath::Clamp(float(Extent.X*Extent.Y*Extent.Z/1800),.7f,6.f):Metal?8.f:2.f,true);
   // Authored books often overlap a little on shelves. Activate only when touched, so starting a level cannot scatter them.
   Box->SetLinearDamping(.25f);Box->SetAngularDamping(.8f);Body=Box;
   It->SetReplicates(true);It->SetReplicateMovement(true);
  }
  FContact Data;Data.LastLocation=Body->GetComponentLocation();Data.Sound=Book?TEXT("PropBook"):Metal?TEXT("PropMetal"):Ceramic?TEXT("PropCeramic"):TEXT("PropWood");
  Contacts.Add(Body,Data);Body->SetNotifyRigidBodyCollision(true);Body->OnComponentHit.AddDynamic(this,&AGlistPropGameplay::Contact);++Count;
 }
 UE_LOG(LogTemp,Display,TEXT("GLIST_PROP_CONTACTS_READY count=%d"),Count);
}
void AGlistPropGameplay::Contact(UPrimitiveComponent* Body,AActor* Other,UPrimitiveComponent* OtherBody,FVector Impulse,const FHitResult& Hit)
{
 auto* Data=Contacts.Find(Body);if(!Data||!Other||Other==Body->GetOwner())return;
 if(!Body->IsSimulatingPhysics())
 {
  if(!Other->IsA<APawn>()&&(!OtherBody||!OtherBody->IsSimulatingPhysics()||OtherBody->GetPhysicsLinearVelocity().Size()<35))return;
  Body->SetSimulatePhysics(true);Body->WakeRigidBody();
  const FVector Away=(Body->GetComponentLocation()-Other->GetActorLocation()).GetSafeNormal2D();
  Body->AddImpulse((Away*65+FVector(0,0,12))*Body->GetMass());
 }
 const float Now=GetWorld()->GetTimeSeconds();
 const float Speed=FMath::Max(float(Body->GetPhysicsLinearVelocity().Size()),float(Impulse.Size()/FMath::Max(Body->GetMass(),.2f)));
 if(Speed<20||Now<1.5f||Now-Data->LastTime<.3f||FVector::DistSquared(Data->LastLocation,Body->GetComponentLocation())<9.f)return;
 Data->LastTime=Now;Data->LastLocation=Body->GetComponentLocation();
 const FName Sound(*FString::Printf(TEXT("%s%d"),*Data->Sound.ToString(),FMath::RandRange(1,3)));
 GlistAudio::Play(GetWorld(),Sound,Hit.ImpactPoint,FMath::GetMappedRangeValueClamped(FVector2D(20,350),FVector2D(.07f,.32f),Speed),FMath::FRandRange(.92f,1.05f));
}
