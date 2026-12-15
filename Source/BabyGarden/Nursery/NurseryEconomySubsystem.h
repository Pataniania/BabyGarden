// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "GameplayTagContainer.h"
#include "UObject/PrimaryAssetId.h"
#include "Nursery/BabyStatTypes.h"
#include "NurseryEconomySubsystem.generated.h"

class AActor;
class ACharacter;
class UBabyStatTrackerSubsystem;
class UNurseryActionDataAsset;
class UNurseryUpgradeDataAsset;

/**
 * One purchasable item. Items are your existing item Blueprints (BP_ItemsBase children): ItemId is just a
 * stable key (type "Item" + Blueprint asset name, e.g. Item:BP_Diaper), no Asset Manager registration needed.
 */
USTRUCT(BlueprintType)
struct BABYGARDEN_API FNurseryShopEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	FPrimaryAssetId ItemId;

	/** Optional: the item Blueprint class to spawn / hand over after purchase (e.g. BP_Diaper). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	TSoftClassPtr<AActor> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop", meta = (ClampMin = "0"))
	int32 CurrencyCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop", meta = (ClampMin = "0", ClampMax = "100"))
	float MinOverallHappiness = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	FGameplayTagContainer RequiredTags;
};

/** Everything that must persist. Plain types only, so it serializes to JSON (PlayFab user data) as is. */
USTRUCT(BlueprintType)
struct BABYGARDEN_API FNurseryProgressSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progress")
	int32 Currency = 0;

	/** Granted unlock tags, as tag names ("Unlock.Area.Playroom"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progress")
	TArray<FName> UnlockedTags;

	/** Owned items as FPrimaryAssetId strings ("Item:BP_Diaper"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progress")
	TArray<FString> OwnedItems;

	/** Upgrade save key -> level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progress")
	TMap<FName, int32> UpgradeLevels;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCurrencyChanged, int32, NewCurrency, int32, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUnlockTagGranted, FGameplayTag, Tag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnUpgradePurchased, UNurseryUpgradeDataAsset*, Upgrade, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnItemPurchased, FPrimaryAssetId, ItemId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNurseryActionPerformed, UNurseryActionDataAsset*, Action, AActor*, TargetBaby);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNurseryProgressChanged);

/**
 * Soft currency, unlock tags, care actions, item purchases and incremental upgrades.
 * Depends on UBabyStatTrackerSubsystem for happiness and baby stats.
 * OnNurseryProgressChanged fires after ANY persistent change: hook your UPlayFabManagerSubsystem there
 * and call ExportProgressToJson() / ImportProgressFromJson() (or Get/ApplyProgressSnapshot).
 */
UCLASS()
class BABYGARDEN_API UNurseryEconomySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject (re-applies the move speed bonus when a new player character appears)
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bActive && !HasAnyFlags(RF_ClassDefaultObject); }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UNurseryEconomySubsystem, STATGROUP_Tickables); }

	// ---- Events ----
	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnCurrencyChanged OnCurrencyChanged;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnUnlockTagGranted OnUnlockTagGranted;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnUpgradePurchased OnUpgradePurchased;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnItemPurchased OnItemPurchased;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnNurseryActionPerformed OnActionPerformed;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Events")
	FOnNurseryProgressChanged OnProgressChanged;

	// ---- Currency ----
	UFUNCTION(BlueprintCallable, Category = "Nursery|Currency")
	int32 GetCurrency() const { return Currency; }

	UFUNCTION(BlueprintCallable, Category = "Nursery|Currency")
	void AddCurrency(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Nursery|Currency")
	bool TrySpendCurrency(int32 Amount);

	// ---- Unlock tags ----
	UFUNCTION(BlueprintCallable, Category = "Nursery|Unlocks")
	bool HasUnlockTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Unlocks")
	bool HasAllUnlockTags(const FGameplayTagContainer& Tags) const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Unlocks")
	FGameplayTagContainer GetUnlockedTags() const { return UnlockedTags; }

	/** Returns true if the tag was newly granted. */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Unlocks")
	bool GrantUnlockTag(FGameplayTag Tag);

	// ---- Requirements ----
	/** Checks overall happiness, unlock tags and affordability (does not spend anything). */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Requirements")
	ENurseryResult CheckRequirements(float MinOverallHappiness, const FGameplayTagContainer& RequiredTags, int32 CurrencyCost) const;

	// ---- Care actions ----
	UFUNCTION(BlueprintCallable, Category = "Nursery|Actions")
	ENurseryResult CheckActionRequirements(UNurseryActionDataAsset* Action, AActor* TargetBaby) const;

	/** Pays the cost, applies the stat deltas to the baby (through IBabyStatsInterface), awards currency, grants tags. */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Actions")
	ENurseryResult PerformAction(UNurseryActionDataAsset* Action, AActor* TargetBaby);

	// ---- Items ----
	UFUNCTION(BlueprintCallable, Category = "Nursery|Shop")
	bool OwnsItem(FPrimaryAssetId ItemId) const { return OwnedItems.Contains(ItemId); }

	UFUNCTION(BlueprintCallable, Category = "Nursery|Shop")
	TArray<FPrimaryAssetId> GetOwnedItems() const { return OwnedItems.Array(); }

	UFUNCTION(BlueprintCallable, Category = "Nursery|Shop")
	ENurseryResult TryPurchaseItem(const FNurseryShopEntry& Entry);

	// ---- Upgrades ----
	/** Makes an upgrade known so its bonus is counted (upgrades listed in Project Settings > Nursery are registered automatically). */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	void RegisterUpgrade(UNurseryUpgradeDataAsset* Upgrade);

	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	int32 GetUpgradeLevel(UNurseryUpgradeDataAsset* Upgrade) const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	int32 GetNextUpgradeCost(UNurseryUpgradeDataAsset* Upgrade) const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	ENurseryResult TryPurchaseUpgrade(UNurseryUpgradeDataAsset* Upgrade);

	/** Sum of SpeedBonusPerLevel * level over all registered upgrades. */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	float GetTotalMoveSpeedBonus() const;

	/** MaxWalkSpeed = class default MaxWalkSpeed + GetTotalMoveSpeedBonus(). */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	void ApplyMoveSpeedToCharacter(ACharacter* Character);

	UFUNCTION(BlueprintCallable, Category = "Nursery|Upgrades")
	void ApplyMoveSpeedToPlayer();

	/** When true (default) the bonus is re-applied automatically whenever a new player character shows up (level load, respawn). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Upgrades")
	bool bAutoApplyMoveSpeed = true;

	// ---- Persistence (PlayFab hook) ----
	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	FNurseryProgressSnapshot GetProgressSnapshot() const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	void ApplyProgressSnapshot(const FNurseryProgressSnapshot& Snapshot);

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	FString ExportProgressToJson() const;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	bool ImportProgressFromJson(const FString& Json);

	/** Wipes currency, tags, items and upgrade levels (debug / new game). */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	void ResetProgress();

private:
	UBabyStatTrackerSubsystem* GetTracker() const;
	void NotifyProgressChanged();

	int32 Currency = 20000;
	FGameplayTagContainer UnlockedTags;
	TSet<FPrimaryAssetId> OwnedItems;
	TMap<FName, int32> UpgradeLevels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNurseryUpgradeDataAsset>> RegisteredUpgrades;

	TWeakObjectPtr<ACharacter> LastSpeedCharacter;

	bool bActive = false;
	float SpeedCheckTimer = 0.f;
};
