#pragma once
#include "CoreMinimal.h"
class UWorld;
namespace GlistAudio
{
    enum class ESurface : uint8 { Sand, Concrete, Water, Metal };
    GLISTPRISON_API ESurface SurfaceAt(UWorld* World,const FHitResult& Hit);
    GLISTPRISON_API bool IsMetal(const FHitResult& Hit);
    GLISTPRISON_API void Play(UWorld* World,FName Name,const FVector& Position,float Volume=.25f,float Pitch=1.f);
    GLISTPRISON_API FName LandingName(ESurface Surface);
    GLISTPRISON_API void PlayUI(const UObject* Context,FName Name,float Volume=.16f);
}
