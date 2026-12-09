// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "BabyStatTypes.generated.h"

/**
 * The four baby stats tracked by the nursery system.
 * Contract: every value that crosses IBabyStatsInterface is 0..100 and HIGHER IS BETTER
 * (Hunger 100 = fully fed, Sleepiness 100 = fully rested, Cleanliness 100 = clean, Happiness 100 = delighted).
 * Your Blueprint maps its own variables to this scale (see README).
 */
UENUM(BlueprintType)
enum class EBabyStatType : uint8
{
	Happiness   UMETA(DisplayName = "Happiness"),
	Sleepiness  UMETA(DisplayName = "Sleepiness"),
	Cleanliness UMETA(DisplayName = "Cleanliness"),
	Hunger      UMETA(DisplayName = "Hunger"),
	Count       UMETA(Hidden)
};

/** Outcome of a requirement check, an action, a purchase or a gate unlock. */
UENUM(BlueprintType)
enum class ENurseryResult : uint8
{
	Success,
	InvalidRequest,
	NoTargetBaby,
	NotEnoughHappiness,
	BabyStatTooLow,
	MissingUnlockTags,
	NotEnoughCurrency,
	AlreadyOwned,
	MaxLevelReached
};
