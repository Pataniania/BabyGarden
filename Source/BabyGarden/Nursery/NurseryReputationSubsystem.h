// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NurseryReputationSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReputationChanged, float, NewReputation, float, Delta);

/**
 * Nursery reputation, 0..MaxReputation (starts full). Parents waiting too long, unhappy babies, etc.
 * call AddReputation with a negative amount; good service can give it back with a positive one.
 */
UCLASS()
class BABYGARDEN_API UNurseryReputationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintAssignable, Category = "Nursery|Reputation")
	FOnReputationChanged OnReputationChanged;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Reputation")
	float GetReputation() const { return Reputation; }

	/** 0..1, handy for a progress bar. */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Reputation")
	float GetReputationPercent() const { return MaxReputation > 0.f ? Reputation / MaxReputation : 0.f; }

	/** Adds Delta (negative = penalty), clamped to 0..MaxReputation. Returns the new value. */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Reputation")
	float AddReputation(float Delta);

	UFUNCTION(BlueprintCallable, Category = "Nursery|Reputation")
	void ResetReputation();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Reputation", meta = (ClampMin = "1.0"))
	float MaxReputation = 100.f;

private:
	float Reputation = 100.f;
};
