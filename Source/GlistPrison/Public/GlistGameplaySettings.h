#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GlistGameplaySettings.generated.h"
class USoundClass;
class USoundMix;

/** Local preferences, written to Saved/Config, never to the level or replicated game state. */
UCLASS(Config=GameUserSettings)
class GLISTPRISON_API UGlistGameplaySettings : public UObject
{
 GENERATED_BODY()
public:
 static UGlistGameplaySettings* Get();
 void ResetGameplay();
 void ResetAudio();
 void ApplyAudio(const UObject* WorldContext);
 USoundClass* GetMusicSoundClass();
 UPROPERTY(Config) float MusicVolume=1.f;
 UPROPERTY(Config) float EffectsVolume=1.f;
 UPROPERTY(Config) int32 AudioPreferenceVersion=0;
 UPROPERTY(Config) int32 Language=1;
 UPROPERTY(Config) bool bSubtitles=true;
 UPROPERTY(Config) int32 SubtitleSize=1;
 UPROPERTY(Config) bool bTutorials=false;
 UPROPERTY(Config) int32 TutorialPreferenceVersion=0;
 UPROPERTY(Config) bool bHUD=true;
 UPROPERTY(Config) bool bCrosshair=true;
 UPROPERTY(Config) float FieldOfView=90.f;
 UPROPERTY(Config) bool bCameraShake=true;
private:
 UPROPERTY(Transient) TObjectPtr<USoundClass> MusicClass;
 UPROPERTY(Transient) TObjectPtr<USoundClass> EffectsClass;
 UPROPERTY(Transient) TObjectPtr<USoundClass> OutdoorAmbienceClass;
 UPROPERTY(Transient) TObjectPtr<USoundMix> AudioMix;
};
