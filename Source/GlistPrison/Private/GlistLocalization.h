#pragma once
#include "GlistGameplaySettings.h"
inline FString GlistText(const TCHAR* English,const TCHAR* Russian)
{
    return UGlistGameplaySettings::Get()->Language==0?Russian:English;
}
