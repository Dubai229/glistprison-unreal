#pragma once

#include "VoxelGenerators/VoxelGenerator.h"
#include "GlistDigVoxelGenerator.generated.h"

UCLASS()
class UGlistDigVoxelGenerator final : public UVoxelGenerator
{
    GENERATED_BODY()

public:
    virtual TVoxelSharedRef<FVoxelGeneratorInstance> GetInstance() override;
};
