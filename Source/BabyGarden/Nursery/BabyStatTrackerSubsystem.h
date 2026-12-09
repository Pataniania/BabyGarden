// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Nursery/BabyStatTypes.h"
#include "BabyStatTrackerSubsystem.generated.h"

class AActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnOverallHappinessChanged, float, NewOverallHappiness);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAnyBabyStatUpdated, AActor*, Baby, EBabyStatType, Stat, float, NewValue);

/**
 * Reads the stats of every baby that implements IBabyStatsInterface. It never stores baby state:
 * values are read live from your existing variables through the interface. It only remembers the
 * last values it saw so it can fire change events.
 *
 * Babies are discovered automatically (every DiscoveryInterval seconds) or registered by hand.
 * Overall happiness = average of the Happiness stat over all tracked babies (0 when there are none).
 */
UCLASS()
class BABYGARDEN_API UBabyStatTrackerSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bActive && !HasAnyFlags(RF_ClassDefaultObject); }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBabyStatTrackerSubsystem, STATGROUP_Tickables); }

	// ---- Events ----
	UPROPERTY(BlueprintAssignable, Category = "Baby|Stats")
	FOnOverallHappinessChanged OnOverallHappinessChanged;

	UPROPERTY(BlueprintAssignable, Category = "Baby|Stats")
	FOnAnyBabyStatUpdated OnAnyBabyStatUpdated;

	// ---- Registration (optional: babies are also auto-discovered) ----
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	void RegisterBaby(AActor* Baby);

	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	void UnregisterBaby(AActor* Baby);

	// ---- Aggregation ----
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	TArray<AActor*> GetAllTrackedBabies() const;

	/** Average Happiness (0..100) over all tracked babies. */
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	float GetOverallHappiness() const;

	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	float GetAverageStat(EBabyStatType Stat) const;

	/** Reads one stat of one baby. Returns false if the actor does not implement IBabyStatsInterface. */
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	bool GetBabyStat(AActor* Baby, EBabyStatType Stat, float& OutValue) const;

	/** Applies a delta through the interface (your Blueprint does the clamping), then refreshes events immediately. */
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	bool ApplyStatDelta(AActor* Baby, EBabyStatType Stat, float Delta);

	/** Re-discovers babies and re-reads every stat right now (fires the events). */
	UFUNCTION(BlueprintCallable, Category = "Baby|Stats")
	void ForceRefresh();

	// ---- Tuning ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Stats", meta = (ClampMin = "0.05"))
	float PollInterval = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Stats", meta = (ClampMin = "0.25"))
	float DiscoveryInterval = 2.f;

	/** A stat must move by more than this to count as a change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Stats", meta = (ClampMin = "0.0"))
	float ChangeTolerance = 0.01f;

private:
	static constexpr int32 StatCount = static_cast<int32>(EBabyStatType::Count);

	struct FTrackedBaby
	{
		TWeakObjectPtr<AActor> Actor;
		float LastValues[StatCount] = {};
		bool bHasValues = false;
	};

	void DiscoverBabies();
	void PollBabies();
	void RefreshOverallHappiness();

	TArray<FTrackedBaby> Tracked;

	bool bActive = false;
	float DiscoveryTimer = 0.f;
	float PollTimer = 0.f;
	float CachedOverallHappiness = 0.f;
};
