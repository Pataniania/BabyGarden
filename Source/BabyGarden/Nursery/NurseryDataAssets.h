// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "Nursery/BabyStatTypes.h"
#include "NurseryDataAssets.generated.h"

class UTexture2D;

/** A care action (change diaper, feed...). Fully data driven: requirements, stat effects, rewards, unlocks. */
UCLASS(BlueprintType)
class BABYGARDEN_API UNurseryActionDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---- Identity / display ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FGameplayTag ActionTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TSoftObjectPtr<UTexture2D> Icon;

	// ---- Requirements ----
	/** Minimum average Happiness over all tracked babies (0 = no requirement). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = "0", ClampMax = "100"))
	float MinOverallHappiness = 0.f;

	/** Minimum value the TARGET baby must have for given stats (0..100, higher = better). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
	TMap<EBabyStatType, float> MinTargetBabyStats;

	/** Unlock tags that must already be granted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = "0"))
	int32 CurrencyCost = 0;

	// ---- Effects ----
	/** Deltas applied to the target baby (0..100 scale), e.g. Cleanliness +25, Happiness +10. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TMap<EBabyStatType, float> StatDeltas;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	int32 CurrencyReward = 0;

	/** Tags granted globally when the action is performed (e.g. Unlock.Area.Playroom). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	FGameplayTagContainer GrantedUnlockTags;
};

/** An unlockable area / feature (DA_Unlock_Playroom, DA_Unlock_Garden). Read by AUnlockableAreaActor. */
UCLASS(BlueprintType)
class BABYGARDEN_API UNurseryUnlockDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Tag granted when the area is unlocked, e.g. Unlock.Area.Playroom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	FGameplayTag UnlockTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = "0", ClampMax = "100"))
	float RequiredOverallHappiness = 0.f;

	/** Other unlock tags that must be granted first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
	FGameplayTagContainer RequiredTags;

	/** 0 = unlocks automatically once the requirements are met. > 0 = the player must pay (TryUnlock on the gate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = "0"))
	int32 CurrencyCost = 0;
};

/** A repeatable upgrade. Cost for the next level = BaseCost * CostMultiplier ^ CurrentLevel. */
UCLASS(BlueprintType)
class BABYGARDEN_API UNurseryUpgradeDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable key used in save data. Leave empty to use the asset name (do not rename the asset afterwards). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FName UpgradeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	int32 BaseCost = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "1.0"))
	float CostMultiplier = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "1"))
	int32 MaxLevel = 5;

	/** Added to MaxWalkSpeed per level (Unreal units/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float SpeedBonusPerLevel = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = "0", ClampMax = "100"))
	float RequiredOverallHappiness = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
	FGameplayTagContainer RequiredTags;

	/** Cost of the NEXT level when the upgrade is at CurrentLevel. */
	UFUNCTION(BlueprintPure, Category = "Upgrade")
	int32 GetCostForLevel(int32 CurrentLevel) const;

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	float GetSpeedBonusForLevel(int32 Level) const;

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	FName GetSaveKey() const;
};

/**
 * Project Settings > Game > Nursery. Lists the upgrades the economy subsystem knows about at startup
 * (needed so the speed bonus can be re-applied after loading a save, before any purchase happens).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Nursery"))
class BABYGARDEN_API UNurserySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNurserySettings()
	{
		CategoryName = TEXT("Game");
		SectionName = TEXT("Nursery");
	}

	UPROPERTY(Config, EditAnywhere, Category = "Upgrades")
	TArray<TSoftObjectPtr<UNurseryUpgradeDataAsset>> Upgrades;

	UPROPERTY(Config, EditAnywhere, Category = "Economy", meta = (ClampMin = "0"))
	int32 StartingCurrency = 500000000;
};
