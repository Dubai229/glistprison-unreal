#include "GlistGameplaySettings.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
constexpr float LegacyDefaultVolume = .3f;
constexpr float OutdoorAmbienceGain = .85f;
}

UGlistGameplaySettings* UGlistGameplaySettings::Get()
{
 auto* S=GetMutableDefault<UGlistGameplaySettings>();
 const bool bMigrateTutorials=S->TutorialPreferenceVersion<1;
 const bool bMigrateAudio=S->AudioPreferenceVersion<1;
 if(bMigrateTutorials){S->bTutorials=false;S->TutorialPreferenceVersion=1;}
 if(bMigrateAudio)
 {
  if(FMath::IsNearlyEqual(S->MusicVolume,LegacyDefaultVolume)) S->MusicVolume=1.f;
  if(FMath::IsNearlyEqual(S->EffectsVolume,LegacyDefaultVolume)) S->EffectsVolume=1.f;
  S->AudioPreferenceVersion=1;
 }
 S->Language=FMath::Clamp(S->Language,0,6);S->SubtitleSize=FMath::Clamp(S->SubtitleSize,0,2);
 S->FieldOfView=FMath::IsFinite(S->FieldOfView)?FMath::Clamp(S->FieldOfView,70.f,110.f):90.f;
 S->MusicVolume=FMath::IsFinite(S->MusicVolume)?FMath::Clamp(S->MusicVolume,0.f,1.f):1.f;
 S->EffectsVolume=FMath::IsFinite(S->EffectsVolume)?FMath::Clamp(S->EffectsVolume,0.f,1.f):1.f;
 if(bMigrateTutorials||bMigrateAudio) S->SaveConfig();
 return S;
}
USoundClass* UGlistGameplaySettings::GetMusicSoundClass()
{
 if(!MusicClass)MusicClass=LoadObject<USoundClass>(nullptr,TEXT("/Game/Prison/Audio/Settings/SC_Music.SC_Music"));
 return MusicClass;
}
void UGlistGameplaySettings::ApplyAudio(const UObject* WorldContext)
{
 if(!EffectsClass)EffectsClass=LoadObject<USoundClass>(nullptr,TEXT("/Game/Prison/Audio/Settings/SC_Effects.SC_Effects"));
 if(!OutdoorAmbienceClass)OutdoorAmbienceClass=LoadObject<USoundClass>(nullptr,TEXT("/Game/Prison/Audio/Ambience/SC_ForestOutdoor.SC_ForestOutdoor"));
 if(!AudioMix)AudioMix=LoadObject<USoundMix>(nullptr,TEXT("/Game/Prison/Audio/Settings/SM_UserAudio.SM_UserAudio"));
 if(!AudioMix||!EffectsClass||!GetMusicSoundClass())return;
 UGameplayStatics::SetSoundMixClassOverride(WorldContext,AudioMix,MusicClass,MusicVolume,1.f,.08f,true);
 UGameplayStatics::SetSoundMixClassOverride(WorldContext,AudioMix,EffectsClass,EffectsVolume,1.f,.08f,true);
 if(OutdoorAmbienceClass)
  UGameplayStatics::SetSoundMixClassOverride(WorldContext,AudioMix,OutdoorAmbienceClass,EffectsVolume*OutdoorAmbienceGain,1.f,.08f,false);
 UGameplayStatics::SetBaseSoundMix(WorldContext,AudioMix);
}
void UGlistGameplaySettings::ResetAudio()
{
 MusicVolume=1.f;EffectsVolume=1.f;SaveConfig();
}
void UGlistGameplaySettings::ResetGameplay()
{
 Language=1;bSubtitles=true;SubtitleSize=1;bTutorials=false;bHUD=true;bCrosshair=true;FieldOfView=90.f;bCameraShake=true;
 SaveConfig();
}
