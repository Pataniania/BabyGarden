// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Native Gameplay Tags registered at module load. Add more in Project Settings > Gameplay Tags
// (for example Unlock.Area.Nursery2 or Action.Care.Feed) without touching C++.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Unlock_Area_Playroom);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Unlock_Area_OutdoorGarden);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Action_Care_ChangeDiaper);
