#include "GlistExteriorBuilder.h"

#include "Landscape.h"
#include "LandscapeDataAccess.h"
#include "LandscapeEdit.h"
#include "LandscapeEditLayer.h"
#include "LandscapeInfo.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "GeometryCollection/GeometryCollectionEngineConversion.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

bool UGlistExteriorBuilder::CutDigSiteSubgrade(ALandscape* Terrain, const TArray<FVector>& SiteOrigins)
{
    if (!IsValid(Terrain) || SiteOrigins.IsEmpty()) return false;
    ULandscapeInfo* Info = Terrain->GetLandscapeInfo();
    FIntRect Extent;
    if (!Info || !Info->GetLandscapeExtent(Extent)) return false;
    const FTransform Grid = Terrain->LandscapeActorToWorld();
    UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_SUBGRADE terrain=%s grid=%s layers=%d"),
        *Terrain->GetPathName(), *Grid.ToString(), Terrain->HasLayersContent());
    Terrain->Modify();
    FGuid LayerGuid;
    bool bReusingLayer = false;
    if (Terrain->HasLayersContent())
    {
        const FName LayerName(TEXT("Cell tunnel clearance"));
        int32 Index = Terrain->GetLayerIndex(LayerName);
        bReusingLayer = Index != INDEX_NONE;
        if (Index == INDEX_NONE) Index = Terrain->CreateLayer(LayerName, ULandscapeEditLayer::StaticClass());
        const ULandscapeEditLayerBase* Layer = Terrain->GetEditLayerConst(Index);
        if (!Layer) return false;
        LayerGuid = Layer->GetGuid();
    }
    // Populate both the non-destructive edit layer and the merged height data used by a cooked map.
    // Headless editor sessions cannot merge edit layers on the GPU.
    FLandscapeEditDataInterface Edit(Info, LayerGuid, FApp::CanEverRender());
    FLandscapeEditDataInterface Merged(Info, FGuid(), FApp::CanEverRender());
    for (const FVector& Origin : SiteOrigins)
    {
        const double Inward = Origin.X < 1000 ? 1. : -1.;
        const FVector A = Grid.InverseTransformPosition(Origin + FVector(-51*Inward,-69,0));
        const FVector B = Grid.InverseTransformPosition(Origin + FVector(278*Inward,69,0));
        const int32 X0 = FMath::FloorToInt(FMath::Min(A.X, B.X));
        const int32 X1 = FMath::CeilToInt(FMath::Max(A.X, B.X));
        const int32 Y0 = FMath::FloorToInt(FMath::Min(A.Y, B.Y));
        const int32 Y1 = FMath::CeilToInt(FMath::Max(A.Y, B.Y));
        if (X0 < Extent.Min.X || X1 > Extent.Max.X || Y0 < Extent.Min.Y || Y1 > Extent.Max.Y) return false;
        const float Depth = LayerGuid.IsValid() ? -410. / Grid.GetScale3D().Z
            : Grid.InverseTransformPosition(Origin - FVector(0,0,395)).Z;
        TArray<uint16> Heights;
        Heights.Init(LandscapeDataAccess::GetTexHeight(Depth), (X1-X0+1)*(Y1-Y0+1));
        if (Inward < 0.)
        {
            // The easternmost grid vertex is beyond the building footprint. Leave it at grade.
            for (int32 Row = 0; Row <= Y1-Y0; ++Row)
            {
                Heights[Row*(X1-X0+1) + X1-X0] = LandscapeDataAccess::GetTexHeight(0.f);
                Heights[Row*(X1-X0+1) + X1-X0-1] = LandscapeDataAccess::GetTexHeight(-540.f / Grid.GetScale3D().Z);
            }
        }
        if (LayerGuid.IsValid() && !FApp::CanEverRender())
        {
            TArray<uint16> Base;
            TArray<uint16> Previous;
            const uint16 Neutral = LandscapeDataAccess::GetTexHeight(0.f);
            Base.Init(Neutral, Heights.Num());
            Previous.Init(Neutral, Heights.Num());
            Merged.GetHeightDataFast(X0,Y0,X1,Y1,Base.GetData(),X1-X0+1);
            if (bReusingLayer) Edit.GetHeightDataFast(X0,Y0,X1,Y1,Previous.GetData(),X1-X0+1);
            for (int32 Sample = 0; Sample < Heights.Num(); ++Sample)
            {
                const int32 Combined = int32(Base[Sample]) + int32(Heights[Sample]) - int32(Previous[Sample]);
                Base[Sample] = uint16(FMath::Clamp(Combined, 0, 65535));
            }
            Merged.SetHeightData(X0, Y0, X1, Y1, Base.GetData(), X1-X0+1, true);
        }
        Edit.SetHeightData(X0, Y0, X1, Y1, Heights.GetData(), X1-X0+1, true);
        UE_LOG(LogTemp, Display, TEXT("GLIST_DIG_SUBGRADE bounds=%s .. %s"),
            *Grid.TransformPosition(FVector(X0,Y0,0)).ToString(), *Grid.TransformPosition(FVector(X1,Y1,0)).ToString());
    }
    Edit.Flush();
    Merged.Flush();
    if (LayerGuid.IsValid() && FApp::CanEverRender())
    {
        Terrain->RequestLayersContentUpdateForceAll();
        Terrain->ForceUpdateLayersContent();
    }
    Terrain->RecreateCollisionComponents();
    Terrain->MarkPackageDirty();
    return true;
}

UGeometryCollection* UGlistExteriorBuilder::CreateDigConcreteCollection(UMaterialInterface* Material, const FString& PackagePath)
{
    return CreateDigShardCollection(Material, PackagePath, {});
}

UGeometryCollection* UGlistExteriorBuilder::CreateDigShardCollection(UMaterialInterface* Material, const FString& PackagePath, const TArray<UStaticMesh*>& Pieces)
{
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Material || !Cube || !FPackageName::IsValidLongPackageName(PackagePath)) return nullptr;
    UPackage* Package = CreatePackage(*PackagePath);
    auto* Collection = NewObject<UGeometryCollection>(Package, *FPackageName::GetLongPackageAssetName(PackagePath),
        RF_Public | RF_Standalone | RF_Transactional);
    const FVector Sizes[] = {FVector(8,9,15), FVector(15,9,15), FVector(13,13,15), FVector(10,13,15)};
    const FVector Offsets[] = {FVector(-7.5,-7,0), FVector(4,-7,0), FVector(-5,4.5,0), FVector(6.5,4.5,0)};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sizes); ++Index)
    {
        const UStaticMesh* Mesh = Pieces.IsValidIndex(Index) && Pieces[Index] ? Pieces[Index] : Cube;
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Scale = Sizes[Index] / (Bounds.BoxExtent * 2.);
        const FTransform Piece(FQuat::Identity, Offsets[Index] - Bounds.Origin * Scale, Scale);
        TArray<UMaterialInterface*> Materials;
        Materials.Init(Material, FMath::Max(1, Mesh->GetStaticMaterials().Num()));
        if (!FGeometryCollectionEngineConversion::AppendStaticMesh(Mesh, Materials, Piece, Collection)) return nullptr;
    }
    Collection->EnableClustering = false;
    Collection->InitializeMaterials();
    Collection->CreateSimulationData();
    FAssetRegistryModule::AssetCreated(Collection);
    Collection->MarkPackageDirty();
    return Collection;
}
