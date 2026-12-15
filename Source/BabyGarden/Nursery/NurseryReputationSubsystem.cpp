// BabyGarden - Nursery system
#include "Nursery/NurseryReputationSubsystem.h"

void UNurseryReputationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Reputation = MaxReputation;
}

float UNurseryReputationSubsystem::AddReputation(float Delta)
{
	const float Old = Reputation;
	Reputation = FMath::Clamp(Reputation + Delta, 0.f, MaxReputation);
	if (!FMath::IsNearlyEqual(Old, Reputation))
	{
		OnReputationChanged.Broadcast(Reputation, Reputation - Old);
	}
	return Reputation;
}

void UNurseryReputationSubsystem::ResetReputation()
{
	AddReputation(MaxReputation - Reputation);
}
