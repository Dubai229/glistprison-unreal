#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlistPropGameplay.generated.h"
class UPrimitiveComponent;

/** Adds contact foley and bounded physics to small authored props at runtime only. */
UCLASS()
class GLISTPRISON_API AGlistPropGameplay : public AActor
{
 GENERATED_BODY()
public:
 AGlistPropGameplay();
 virtual void BeginPlay() override;
 UFUNCTION() void Contact(UPrimitiveComponent* Body,AActor* Other,UPrimitiveComponent* OtherBody,FVector Impulse,const FHitResult& Hit);
private:
 struct FContact { FName Sound; float LastTime=-100.f; FVector LastLocation=FVector::ZeroVector; };
 TMap<TWeakObjectPtr<UPrimitiveComponent>,FContact> Contacts;
};
