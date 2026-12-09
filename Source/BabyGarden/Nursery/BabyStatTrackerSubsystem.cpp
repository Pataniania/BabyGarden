// BabyGarden - Nursery system
#include "Nursery/BabyStatTrackerSubsystem.h"
#include "Nursery/BabyStatsInterface.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	bool ImplementsBabyStats(const AActor* Actor)
	{
		return IsValid(Actor) && Actor->GetClass()->ImplementsInterface(UBabyStatsInterface::StaticClass());
	}

	float ReadBabyStat(AActor* Baby, EBabyStatType Stat)
	{
		if (!ImplementsBabyStats(Baby))
		{
			return 0.f;
		}
		return FMath::Clamp(IBabyStatsInterface::Execute_GetBabyStat(Baby, Stat), 0.f, 100.f);
	}
}

void UBabyStatTrackerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DiscoveryTimer = 0.f;
	PollTimer = 0.f;
	CachedOverallHappiness = 0.f;
	bActive = true;
}

void UBabyStatTrackerSubsystem::Deinitialize()
{
	bActive = false;
	Tracked.Reset();
	Super::Deinitialize();
}

void UBabyStatTrackerSubsystem::Tick(float DeltaTime)
{
	DiscoveryTimer -= DeltaTime;
	PollTimer -= DeltaTime;

	if (DiscoveryTimer <= 0.f)
	{
		DiscoveryTimer = DiscoveryInterval;
		DiscoverBabies();
	}
	if (PollTimer <= 0.f)
	{
		PollTimer = PollInterval;
		PollBabies();
	}
}

void UBabyStatTrackerSubsystem::RegisterBaby(AActor* Baby)
{
	if (!ImplementsBabyStats(Baby))
	{
		return;
	}
	for (const FTrackedBaby& Entry : Tracked)
	{
		if (Entry.Actor.Get() == Baby)
		{
			return;
		}
	}
	FTrackedBaby& NewEntry = Tracked.AddDefaulted_GetRef();
	NewEntry.Actor = Baby;
}

void UBabyStatTrackerSubsystem::UnregisterBaby(AActor* Baby)
{
	Tracked.RemoveAll([Baby](const FTrackedBaby& Entry)
	{
		return Entry.Actor.Get() == Baby;
	});
}

TArray<AActor*> UBabyStatTrackerSubsystem::GetAllTrackedBabies() const
{
	TArray<AActor*> Result;
	for (const FTrackedBaby& Entry : Tracked)
	{
		if (AActor* Baby = Entry.Actor.Get())
		{
			Result.Add(Baby);
		}
	}
	return Result;
}

float UBabyStatTrackerSubsystem::GetOverallHappiness() const
{
	return GetAverageStat(EBabyStatType::Happiness);
}

float UBabyStatTrackerSubsystem::GetAverageStat(EBabyStatType Stat) const
{
	float Sum = 0.f;
	int32 Count = 0;
	for (const FTrackedBaby& Entry : Tracked)
	{
		if (AActor* Baby = Entry.Actor.Get())
		{
			Sum += ReadBabyStat(Baby, Stat);
			++Count;
		}
	}
	return Count > 0 ? Sum / static_cast<float>(Count) : 0.f;
}

bool UBabyStatTrackerSubsystem::GetBabyStat(AActor* Baby, EBabyStatType Stat, float& OutValue) const
{
	if (!ImplementsBabyStats(Baby))
	{
		OutValue = 0.f;
		return false;
	}
	OutValue = ReadBabyStat(Baby, Stat);
	return true;
}

bool UBabyStatTrackerSubsystem::ApplyStatDelta(AActor* Baby, EBabyStatType Stat, float Delta)
{
	if (!ImplementsBabyStats(Baby))
	{
		return false;
	}
	RegisterBaby(Baby);
	IBabyStatsInterface::Execute_ApplyBabyStatDelta(Baby, Stat, Delta);
	PollBabies();
	return true;
}

void UBabyStatTrackerSubsystem::ForceRefresh()
{
	DiscoverBabies();
	PollBabies();
}

void UBabyStatTrackerSubsystem::DiscoverBabies()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsWithInterface(World, UBabyStatsInterface::StaticClass(), Found);
	for (AActor* Baby : Found)
	{
		RegisterBaby(Baby);
	}
}

void UBabyStatTrackerSubsystem::PollBabies()
{
	struct FPendingUpdate
	{
		TWeakObjectPtr<AActor> Baby;
		EBabyStatType Stat;
		float Value;
	};
	TArray<FPendingUpdate> Pending;

	for (int32 Index = 0; Index < Tracked.Num();)
	{
		AActor* Baby = Tracked[Index].Actor.Get();
		if (!IsValid(Baby))
		{
			Tracked.RemoveAt(Index);
			continue;
		}

		FTrackedBaby& Entry = Tracked[Index];
		const bool bFirstRead = !Entry.bHasValues;
		for (int32 StatIndex = 0; StatIndex < StatCount; ++StatIndex)
		{
			const EBabyStatType Stat = static_cast<EBabyStatType>(StatIndex);
			const float Value = ReadBabyStat(Baby, Stat);
			if (bFirstRead || !FMath::IsNearlyEqual(Entry.LastValues[StatIndex], Value, ChangeTolerance))
			{
				Entry.LastValues[StatIndex] = Value;
				if (!bFirstRead)
				{
					Pending.Add({ Baby, Stat, Value });
				}
			}
		}
		Entry.bHasValues = true;
		++Index;
	}

	// Broadcast after the loop: listeners may register/unregister babies.
	for (const FPendingUpdate& Update : Pending)
	{
		if (AActor* Baby = Update.Baby.Get())
		{
			OnAnyBabyStatUpdated.Broadcast(Baby, Update.Stat, Update.Value);
		}
	}

	RefreshOverallHappiness();
}

void UBabyStatTrackerSubsystem::RefreshOverallHappiness()
{
	const float Current = GetOverallHappiness();
	if (!FMath::IsNearlyEqual(Current, CachedOverallHappiness, ChangeTolerance))
	{
		CachedOverallHappiness = Current;
		OnOverallHappinessChanged.Broadcast(Current);
	}
}
