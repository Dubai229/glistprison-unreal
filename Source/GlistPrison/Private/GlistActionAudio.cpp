#include "GlistActionAudio.h"
#include "GlistLaundryWater.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
FString SurfaceNames(const FHitResult& Hit)
{
    FString Names;
    if(const AActor* A=Hit.GetActor())Names+=A->GetName()+TEXT(" ")+A->GetClass()->GetName();
    if(const UPrimitiveComponent* C=Hit.GetComponent())
    {
        Names+=TEXT(" ")+C->GetName();
        for(int32 I=0;I<C->GetNumMaterials();++I)if(auto* M=C->GetMaterial(I))Names+=TEXT(" ")+M->GetPathName();
        if(const auto* Mesh=Cast<UStaticMeshComponent>(C);Mesh&&Mesh->GetStaticMesh())Names+=TEXT(" ")+Mesh->GetStaticMesh()->GetName();
    }
    if(Hit.PhysMaterial.IsValid())Names+=TEXT(" ")+Hit.PhysMaterial->GetName();
    return Names.ToLower();
}
}
bool GlistAudio::IsMetal(const FHitResult& Hit)
{
    if(const AActor* Actor=Hit.GetActor();Actor&&(Actor->ActorHasTag(TEXT("CellRelease.Collision"))||Actor->ActorHasTag(TEXT("CellRelease.Moving"))))return true;
    const FString N=SurfaceNames(Hit);
    return N.Contains(TEXT("metal"))||N.Contains(TEXT("steel"))||N.Contains(TEXT("iron"))
        ||N.Contains(TEXT("barbell"))||N.Contains(TEXT("rack"))||N.Contains(TEXT("grille"))
        ||N.Contains(TEXT("glistroomdoor"))||N.Contains(TEXT("glistcodegate"))||N.Contains(TEXT("shaftcollision"))
        ||N.Contains(TEXT("cell_door"))||N.Contains(TEXT("cell_grill"))||N.Contains(TEXT("bars"))
        ||N.Contains(TEXT("grate"))||N.Contains(TEXT("gate"))||N.Contains(TEXT("fence"));
}
GlistAudio::ESurface GlistAudio::SurfaceAt(UWorld* World,const FHitResult& Hit)
{
    // Puddles are thin visual surfaces, not blocking collision. Test the actual shoreline above the floor.
    for(TActorIterator<AGlistLaundryWater> It(World);It;++It)
    {
        FVector Local=It->GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
        const FVector OnWater=It->GetActorTransform().TransformPosition(FVector(Local.X,Local.Y,0));
        if(FMath::Abs(OnWater.Z-Hit.ImpactPoint.Z)<8.f&&It->WetnessAt(OnWater)>.65f)return ESurface::Water;
    }
    if(IsMetal(Hit))return ESurface::Metal;
    const FString N=SurfaceNames(Hit);
    if(N.Contains(TEXT("shower_wet"))||N.Contains(TEXT("water_surface")))return ESurface::Water;
    if(N.Contains(TEXT("sand"))||N.Contains(TEXT("dirt"))||N.Contains(TEXT("gravel"))
        ||N.Contains(TEXT("asphalt"))||N.Contains(TEXT("yard_ground"))||N.Contains(TEXT("ground_rough")))return ESurface::Sand;
    return ESurface::Concrete;
}
FName GlistAudio::LandingName(ESurface Surface)
{
    const TCHAR* Prefix=Surface==ESurface::Water?TEXT("LandWater"):Surface==ESurface::Sand?TEXT("LandSand")
        :Surface==ESurface::Metal?TEXT("LandMetal"):TEXT("LandConcrete");
    return FName(*FString::Printf(TEXT("%s%d"),Prefix,FMath::RandRange(1,3)));
}

namespace
{
USoundBase* ActionSound(FName Name)
{
    static TMap<FName,TStrongObjectPtr<USoundBase>> Sounds;
    auto* Entry=Sounds.Find(Name);
    if(!Entry)
    {
        auto* Loaded=LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/Prison/Audio/Actions/S_%s"),*Name.ToString()));
        if(!Loaded)return nullptr;
        Entry=&Sounds.Add(Name,TStrongObjectPtr<USoundBase>(Loaded));
    }
    return Entry->Get();
}
}
void GlistAudio::Play(UWorld* World,FName Name,const FVector& Position,float Volume,float Pitch)
{
    if(!World||World->GetNetMode()==NM_DedicatedServer)return;
    auto* Sound=ActionSound(Name);if(!Sound)return;
    static TStrongObjectPtr<USoundAttenuation> Attenuation;
    if(!Attenuation.IsValid())
    {
        Attenuation.Reset(NewObject<USoundAttenuation>());
        Attenuation->Attenuation.bAttenuate=true;
        Attenuation->Attenuation.AttenuationShapeExtents=FVector(150.f,0,0);
        Attenuation->Attenuation.FalloffDistance=1300.f;
    }
    UGameplayStatics::PlaySoundAtLocation(World,Sound,Position,FMath::Clamp(Volume,0.f,.65f),Pitch,0.f,Attenuation.Get());
    if(FParse::Param(FCommandLine::Get(),TEXT("GlistAudioTest")))UE_LOG(LogTemp,Display,TEXT("GLIST_ACTION_SOUND name=%s gain=%.2f at=%s"),*Name.ToString(),Volume,*Position.ToString());
}

void GlistAudio::PlayUI(const UObject* Context,FName Name,float Volume)
{
    if(auto* Sound=ActionSound(Name))UGameplayStatics::PlaySound2D(Context,Sound,Volume);
    if(FParse::Param(FCommandLine::Get(),TEXT("GlistAudioTest")))UE_LOG(LogTemp,Display,TEXT("GLIST_UI_SOUND name=%s gain=%.2f"),*Name.ToString(),Volume);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "GlistBenchPress.h"
#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlistActionAudioTest,"Glist.Audio.ActionContacts",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGlistActionAudioTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto* Floor=World->SpawnActor<AActor>();Floor->Rename(TEXT("ConcreteFloor"));
    auto* Component=NewObject<UBoxComponent>(Floor,TEXT("FloorContact"));
    FHitResult Hit(Floor,Component,FVector::ZeroVector,FVector::UpVector);
    TestTrue(TEXT("Interior floor selects concrete"),GlistAudio::SurfaceAt(World,Hit)==GlistAudio::ESurface::Concrete);
    Floor->Rename(TEXT("Fine_Asphalt_YardGround"));
    TestTrue(TEXT("Owner's sandy yard selects sand"),GlistAudio::SurfaceAt(World,Hit)==GlistAudio::ESurface::Sand);
    Floor->Rename(TEXT("IronRack"));
    TestTrue(TEXT("A jump into the rack selects metal"),GlistAudio::SurfaceAt(World,Hit)==GlistAudio::ESurface::Metal);
    auto* Water=World->SpawnActor<AGlistLaundryWater>(FVector(1000,1000,1.5),FRotator::ZeroRotator);
    Hit.ImpactPoint=FVector(1000,1000,0);
    TestTrue(TEXT("Water overrides the metal/concrete underneath, including its floor offset"),GlistAudio::SurfaceAt(World,Hit)==GlistAudio::ESurface::Water);
    Hit.ImpactPoint.Z=45;
    TestTrue(TEXT("Landing on furniture above a puddle does not splash"),GlistAudio::SurfaceAt(World,Hit)==GlistAudio::ESurface::Metal);
    auto* Bench=World->SpawnActor<AGlistBenchPress>(FVector(2000,0,200),FRotator::ZeroRotator);
    FHitResult Collision;
    TestTrue(TEXT("The resting shaft blocks a walking capsule"),World->SweepSingleByChannel(Collision,FVector(1900,0,200),FVector(2100,0,200),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,90)));
    TestTrue(TEXT("Collision is the bench shaft"),Collision.GetActor()==Bench);
    for(const TCHAR* Name:{TEXT("FemaleJump"),TEXT("MaleJump"),TEXT("FemaleLift"),TEXT("MaleLift"),TEXT("FemaleInhale"),TEXT("MaleInhale"),TEXT("MetalDoor"),TEXT("MetalGrille"),TEXT("LandSand1"),TEXT("LandSand2"),TEXT("LandSand3"),TEXT("LandConcrete1"),TEXT("LandConcrete2"),TEXT("LandConcrete3"),TEXT("LandMetal1"),TEXT("LandMetal2"),TEXT("LandMetal3"),TEXT("LandWater1"),TEXT("LandWater2"),TEXT("LandWater3")})
    {
        auto* Sound=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Prison/Audio/Actions/S_%s"),Name));
        if(TestNotNull(Name,Sound))
        {
            TestTrue(TEXT("Foley has playable duration"),Sound->Duration>.1f&&Sound->Duration<5.f);
            TestTrue(TEXT("Foley follows the effects volume setting"),Sound->SoundClassObject&&Sound->SoundClassObject->GetName()==TEXT("SC_Effects"));
        }
    }
    for(const TCHAR* Name:{TEXT("FemaleEffort1"),TEXT("FemaleEffort2"),TEXT("FemaleEffort3"),TEXT("MaleEffort1"),TEXT("MaleEffort2"),TEXT("MaleEffort3"),TEXT("MetalImpact"),TEXT("KeypadTouch"),TEXT("UISelect")})
    {
        auto* Sound=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Prison/Audio/Actions/S_%s"),Name));
        if(TestNotNull(Name,Sound))TestTrue(TEXT("Short refined effects are playable and use the effects setting"),Sound->Duration>.02f&&Sound->Duration<.5f&&Sound->SoundClassObject&&Sound->SoundClassObject->GetName()==TEXT("SC_Effects"));
    }
    World->DestroyWorld(false);
    return true;
}
#endif
