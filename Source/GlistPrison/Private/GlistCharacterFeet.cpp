#include "GlistCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "SceneView.h"
#include "GameFramework/PlayerController.h"
#include "StaticMeshResources.h"
#include "UObject/ConstructorHelpers.h"

void AGlistCharacter::CreateFirstPersonFeet()
{
    const TCHAR* Paths[]={
        TEXT("/Game/Prison/Characters/FirstPersonFeetV2/Inmate_LeftFoot"),
        TEXT("/Game/Prison/Characters/FirstPersonFeetV2/Inmate_RightFoot"),
        TEXT("/Game/Prison/Characters/FirstPersonFeetV2/Mischief_LeftFoot"),
        TEXT("/Game/Prison/Characters/FirstPersonFeetV2/Mischief_RightFoot"),
        TEXT("/Game/Prison/Characters/Inmate1101/FirstPerson/Inmate1101_LeftFoot/Inmate1101_LeftFoot"),
        TEXT("/Game/Prison/Characters/Inmate1101/FirstPerson/Inmate1101_RightFoot/Inmate1101_RightFoot")};
    static_assert(UE_ARRAY_COUNT(Paths) == UE_ARRAY_COUNT(FootViewMeshes));
    for(int32 I=0;I<UE_ARRAY_COUNT(Paths);++I)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(Paths[I]);FootViewMeshes[I]=Asset.Object;
    }
    for(int32 Side=0;Side<2;++Side)
    {
        auto* Shoe=CreateDefaultSubobject<UStaticMeshComponent>(Side==0?TEXT("FirstPersonLeftShoe"):TEXT("FirstPersonRightShoe"));
        FirstPersonFeet[Side]=Shoe;Shoe->SetupAttachment(FirstPersonCamera);
        Shoe->SetCollisionProfileName(TEXT("NoCollision"));Shoe->SetGenerateOverlapEvents(false);
        Shoe->SetOnlyOwnerSee(true);Shoe->SetCastShadow(false);Shoe->SetVisibility(false);
        Shoe->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Shoe->SetRelativeScale3D(FVector(.8f));
    }
}
void AGlistCharacter::RefreshFirstPersonBody()
{
    auto* BodyMesh=GetMesh();
    // Keep the entire animated character intact, including its world shadow and all sockets.
    BodyMesh->SetOwnerNoSee(bFirstPerson);
    if(VisibilityMesh.Get()!=BodyMesh->GetSkeletalMeshAsset())
    {
        BodyMesh->UnHideBoneByName(TEXT("mixamorig_Spine"));BodyMesh->UnHideBoneByName(TEXT("mixamorig_Head"));
        VisibilityMesh=BodyMesh->GetSkeletalMeshAsset();
        for(int32 Side=0;Side<2;++Side)
        {
            const int32 AssetIndex = CharacterVariant * 2 + Side;
            auto* Shoe=FirstPersonFeet[Side].Get();
            auto* Asset = AssetIndex < UE_ARRAY_COUNT(FootViewMeshes) ? FootViewMeshes[AssetIndex].Get() : nullptr;
            Shoe->SetStaticMesh(Asset);Shoe->SetMaterial(0,BodyMesh->GetMaterial(0));FootViewVertices[Side].Reset();
            if(Asset&&Asset->GetRenderData()&&Asset->GetRenderData()->LODResources.Num())
            {
                const auto& Buffer=Asset->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
                if(Buffer.GetAllowCPUAccess())for(uint32 I=0;I<Buffer.GetNumVertices();++I)FootViewVertices[Side].Add(Buffer.VertexPosition(I));
            }
        }
    }
    const FRotator View=Controller?Controller->GetControlRotation().GetNormalized():FirstPersonCamera->GetComponentRotation();
    const float Reveal=FMath::SmoothStep(50.f,75.f,-float(View.Pitch));
    const auto* LocalPC=Cast<APlayerController>(Controller);
    const bool Visible=IsLocallyControlled()&&bFirstPerson&&LocalPC&&LocalPC->GetViewTarget()==this&&!GetPullUpBar()&&!IsSleeping()&&!IsSeated()&&Reveal>0.f;
    int32 Width=1920,Height=1080;if(auto* PC=Cast<APlayerController>(Controller))PC->GetViewportSize(Width,Height);
    double TanVertical=FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView*.5))*FMath::Max(1,Height)/FMath::Max(1,Width);
    if(auto* PC=Cast<APlayerController>(Controller))if(auto* Player=PC->GetLocalPlayer())
    {
        FSceneViewProjectionData Projection;
        if(Player->ViewportClient&&Player->GetProjectionData(Player->ViewportClient->Viewport,Projection))
            TanVertical=1.0/Projection.ProjectionMatrix.M[1][1];
    }
    if(FirstPersonCamera->bEnableFirstPersonFieldOfView)
        TanVertical*=FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FirstPersonFieldOfView*.5))/FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView*.5));
    // Place the topmost shoe vertex in the bottom 6% of the view at any FOV/aspect ratio.
    const double ScreenY=FMath::Lerp(1.15,.76,double(Reveal));
    const double K=ScreenY*TanVertical;
    for(int32 Side=0;Side<2;++Side)
    {
        auto* Shoe=FirstPersonFeet[Side].Get();Shoe->SetVisibility(Visible&&!FootViewVertices[Side].IsEmpty());
        if(!Visible||FootViewVertices[Side].IsEmpty())continue;
        const FName Bone=Side==0?TEXT("mixamorig_LeftFoot"):TEXT("mixamorig_RightFoot");
        const FQuat TargetRotation=View.Quaternion().Inverse()*BodyMesh->GetSocketQuaternion(Bone);
        const FQuat Rotation=FQuat::Slerp(Shoe->GetRelativeRotation().Quaternion(),TargetRotation,1.f-FMath::Exp(-14.f*GetWorld()->GetDeltaSeconds())).GetNormalized();
        const FVector3f Direction(Rotation.UnrotateVector(FVector(K,0,1))*.8);
        float Support=-FLT_MAX;
        for(const FVector3f& Point:FootViewVertices[Side])Support=FMath::Max(Support,FVector3f::DotProduct(Point,Direction));
        Shoe->SetRelativeRotation(Rotation);
        Shoe->SetRelativeLocation(FVector(40,Side==0?-12.f:12.f,-K*40-Support));
    }
}
