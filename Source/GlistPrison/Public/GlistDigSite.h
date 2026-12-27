#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlistDigSite.generated.h"

class AGlistCharacter;
class UStaticMeshComponent;
class UNiagaraSystem;
class UPointLightComponent;
class USoundBase;
class USoundAttenuation;
class UGeometryCollection;
class AVoxelWorld;

UENUM(BlueprintType, meta=(ScriptName="GlistDigToolKind"))
enum class EGlistDigTool : uint8 { Hammer, Shovel };

UCLASS(Blueprintable)
class GLISTPRISON_API AGlistDigTool : public AActor
{
    GENERATED_BODY()

public:
    AGlistDigTool();
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool CanPickUp(const AGlistCharacter& Player, const FRotator& View) const;
    bool TryPickUp(AGlistCharacter& Player, const FRotator& View);
    void Drop();
    bool TryUse(AGlistCharacter& Player, const FRotator& View);
    void UpdateHeldPose(float Gesture);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tool") EGlistDigTool Kind = EGlistDigTool::Hammer;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tool", meta=(ClampMin="1")) int32 Power = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tool", meta=(ClampMin=".15")) float Cooldown = .55f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tool", meta=(ClampMin="60")) float PickupRange = 240.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tool", meta=(ClampMin="60")) float WorkRange = 305.f;
    UPROPERTY(EditAnywhere, Category="Tool") TObjectPtr<UStaticMesh> MeshOverride;
    UPROPERTY(EditAnywhere, Category="Tool") FTransform ModelOffset;
    UPROPERTY(EditAnywhere, Category="Tool") TObjectPtr<UMaterialInterface> Steel;
    UPROPERTY(EditAnywhere, Category="Tool") TObjectPtr<UMaterialInterface> HandleFinish;

private:
    UFUNCTION() void OnRep_Holder();
    UPROPERTY(ReplicatedUsing=OnRep_Holder) TObjectPtr<AGlistCharacter> Holder;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Handle;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Neck;
    FVector PickupLocation;
    FRotator PickupRotation;
    double NextUse = 0.;
};

USTRUCT(BlueprintType)
struct FGlistDigProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool bActiveSite = false;
    UPROPERTY(BlueprintReadOnly) bool bToiletMoved = false;
    UPROPERTY(BlueprintReadOnly) int32 Cracked = 0;
    UPROPERTY(BlueprintReadOnly) int32 Broken = 0;
    UPROPERTY(BlueprintReadOnly) int32 Soil = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGlistDigStateChanged, const FGlistDigProgress&, Progress);

USTRUCT()
struct FGlistExcavationEdit
{
    GENERATED_BODY()

    UPROPERTY() FIntVector Center = FIntVector::ZeroValue;
    UPROPERTY() uint8 Radius = 3;
};

UCLASS(Blueprintable)
class GLISTPRISON_API AGlistDigSite : public AActor
{
    GENERATED_BODY()

public:
    AGlistDigSite();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool CanMoveToilet(const AGlistCharacter& Player, const FRotator& View) const;
    bool CanClimbOut(const AGlistCharacter& Player) const;
    bool TryMoveToilet(AGlistCharacter& Player, const FRotator& View);
    bool ApplyTool(EGlistDigTool Kind, int32 Power, const FHitResult& Hit);
    bool IsVoxelGround(const AActor* Actor) const;
    AActor* GetVoxelGroundActor() const;
    FVector GetToiletLocation() const;
    UFUNCTION(BlueprintPure, Category="Dig Site") bool IsTunnelOpen() const;
    UFUNCTION(BlueprintPure, Category="Dig Site") float GetDigProgress() const;
    UFUNCTION(BlueprintPure, Category="Dig Site") float GetConcreteProgress() const;
    UFUNCTION(BlueprintPure, Category="Dig Site") AActor* FindFutureTunnelExit() const;
    UPROPERTY(BlueprintAssignable, Category="Dig Site") FGlistDigStateChanged OnDigStateChanged;

    UPROPERTY(EditInstanceOnly, Category="Dig Site") TObjectPtr<AActor> Toilet;
    UPROPERTY(EditInstanceOnly, Category="Dig Site") FVector ToiletOffset = FVector(125, 0, 0);
    UPROPERTY(EditAnywhere, Category="Dig Site", meta=(ClampMin="60")) float ToiletUseRange = 240.f;
    UPROPERTY(EditAnywhere, Category="Dig Site", meta=(ClampMin="2")) int32 HitsPerTile = 2;
    UPROPERTY(EditAnywhere, Category="Dig Site", meta=(ClampMin="4")) int32 RequiredSoil = 12;
    UPROPERTY(EditAnywhere, Category="Dig Site", meta=(ClampMin="0", ClampMax="8")) int32 FragmentsPerTile = 3;
    UPROPERTY(EditAnywhere, Category="Dig Site") TObjectPtr<UMaterialInterface> Concrete;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TObjectPtr<UMaterialInterface> FractureTop;
    UPROPERTY(EditAnywhere, Category="Dig Site") TObjectPtr<UMaterialInterface> Earth;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TObjectPtr<UMaterialInterface> VoxelEarth;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") bool bUseVoxelGround = true;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TArray<TObjectPtr<UStaticMesh>> FractureMeshes;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TArray<TObjectPtr<UStaticMesh>> ExcavationMeshes;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TObjectPtr<UStaticMesh> TunnelRockMesh;
    UPROPERTY(EditAnywhere, Category="Dig Site|Geometry") TObjectPtr<UStaticMesh> BrokenRimMesh;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<UNiagaraSystem> ConcreteDust;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<UNiagaraSystem> SoilDust;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<USoundBase> ConcreteHit;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<USoundBase> SoilHit;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<UGeometryCollection> ConcreteFragments;
    UPROPERTY(EditAnywhere, Category="Dig Site|FX") TObjectPtr<UStaticMesh> LooseDebris;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_State, Category="Dig Site") FGlistDigProgress State;

private:
    UFUNCTION() void OnRep_State();
    UFUNCTION() void OnRep_ExcavationEdits();
    UFUNCTION() void OnVoxelGroundLoaded();
    void EnsureVoxelGround();
    bool Excavate(const FHitResult& Hit, int32 Power);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(NetMulticast, Unreliable) void MulticastImpact(FVector_NetQuantize Point, EGlistDigTool Tool, int32 FracturedTile);
    void SelectSite();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Cover;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BrokenRim;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SoilFloor;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SoilSurface;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Tiles;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Tunnel;
    UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> TunnelDecor;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> TunnelLight;
    UPROPERTY() TObjectPtr<USoundAttenuation> ImpactAttenuation;
    UPROPERTY(Transient) TObjectPtr<AVoxelWorld> VoxelGround;
    UPROPERTY(ReplicatedUsing=OnRep_ExcavationEdits) TArray<FGlistExcavationEdit> ExcavationEdits;
    int32 AppliedExcavationEdits = 0;
    int32 TileDamage[16] = {};
    FVector ClosedToilet;
    float ToiletAlpha = 0.f;
};
