// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Nursery/BabyStatTypes.h"
#include "BabyStatsInterface.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UBabyStatsInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement this on BP_BabyBase (Class Settings > Interfaces). The tracker never stores baby state:
 * it only calls these two functions, so your existing variables stay the single source of truth.
 */
class BABYGARDEN_API IBabyStatsInterface
{
	GENERATED_BODY()

public:
	/** Return the stat as 0..100, higher = better. Map your existing variables here. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Baby|Stats")
	float GetBabyStat(EBabyStatType Stat) const;

	/** Add Delta (can be negative) to the stat, in the same 0..100 scale. Clamp inside your Blueprint. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Baby|Stats")
	void ApplyBabyStatDelta(EBabyStatType Stat, float Delta);
};
