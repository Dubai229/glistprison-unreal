#pragma once
#include "CoreMinimal.h"

FString GlistText(const TCHAR* English);

inline FText GlistLabel(const TCHAR* English)
{
    return FText::FromString(GlistText(English));
}
