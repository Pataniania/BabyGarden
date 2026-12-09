// BabyGarden - Nursery system
#include "Nursery/NurseryEconomySubsystem.h"
#include "Nursery/BabyStatTrackerSubsystem.h"
#include "Nursery/NurseryDataAssets.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "JsonObjectConverter.h"

void UNurseryEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UBabyStatTrackerSubsystem>();
	Super::Initialize(Collection);

	if (const UNurserySettings* Settings = GetDefault<UNurserySettings>())
	{
		Currency = FMath::Max(0, Settings->StartingCurrency);
		for (const TSoftObjectPtr<UNurseryUpgradeDataAsset>& SoftUpgrade : Settings->Upgrades)
		{
			RegisterUpgrade(SoftUpgrade.LoadSynchronous());
		}
	}

	SpeedCheckTimer = 0.f;
	bActive = true;
}

void UNurseryEconomySubsystem::Deinitialize()
{
	bActive = false;
	Super::Deinitialize();
}

void UNurseryEconomySubsystem::Tick(float DeltaTime)
{
	if (!bAutoApplyMoveSpeed)
	{
		return;
	}

	SpeedCheckTimer -= DeltaTime;
	if (SpeedCheckTimer > 0.f)
	{
		return;
	}
	SpeedCheckTimer = 0.5f;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(World, 0);
	if (IsValid(PlayerCharacter) && PlayerCharacter != LastSpeedCharacter.Get())
	{
		LastSpeedCharacter = PlayerCharacter;
		ApplyMoveSpeedToCharacter(PlayerCharacter);
	}
}

UBabyStatTrackerSubsystem* UNurseryEconomySubsystem::GetTracker() const
{
	UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UBabyStatTrackerSubsystem>() : nullptr;
}

void UNurseryEconomySubsystem::NotifyProgressChanged()
{
	OnProgressChanged.Broadcast();
}

// ---------------------------------------------------------------- Currency

void UNurseryEconomySubsystem::AddCurrency(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	Currency = static_cast<int32>(FMath::Min<int64>(MAX_int32, static_cast<int64>(Currency) + Amount));
	OnCurrencyChanged.Broadcast(Currency, Amount);
	NotifyProgressChanged();
}

bool UNurseryEconomySubsystem::TrySpendCurrency(int32 Amount)
{
	if (Amount < 0)
	{
		return false;
	}
	if (Amount == 0)
	{
		return true;
	}
	if (Currency < Amount)
	{
		return false;
	}
	Currency -= Amount;
	OnCurrencyChanged.Broadcast(Currency, -Amount);
	NotifyProgressChanged();
	return true;
}

// ---------------------------------------------------------------- Unlock tags

bool UNurseryEconomySubsystem::HasUnlockTag(FGameplayTag Tag) const
{
	return Tag.IsValid() && UnlockedTags.HasTagExact(Tag);
}

bool UNurseryEconomySubsystem::HasAllUnlockTags(const FGameplayTagContainer& Tags) const
{
	return UnlockedTags.HasAllExact(Tags);
}

bool UNurseryEconomySubsystem::GrantUnlockTag(FGameplayTag Tag)
{
	if (!Tag.IsValid() || UnlockedTags.HasTagExact(Tag))
	{
		return false;
	}
	UnlockedTags.AddTag(Tag);
	OnUnlockTagGranted.Broadcast(Tag);
	NotifyProgressChanged();
	return true;
}

// ---------------------------------------------------------------- Requirements

ENurseryResult UNurseryEconomySubsystem::CheckRequirements(float MinOverallHappiness, const FGameplayTagContainer& RequiredTags, int32 CurrencyCost) const
{
	if (MinOverallHappiness > 0.f)
	{
		const UBabyStatTrackerSubsystem* Tracker = GetTracker();
		if (!Tracker || Tracker->GetOverallHappiness() < MinOverallHappiness)
		{
			return ENurseryResult::NotEnoughHappiness;
		}
	}
	if (!UnlockedTags.HasAllExact(RequiredTags))
	{
		return ENurseryResult::MissingUnlockTags;
	}
	if (CurrencyCost > Currency)
	{
		return ENurseryResult::NotEnoughCurrency;
	}
	return ENurseryResult::Success;
}

// ---------------------------------------------------------------- Care actions

ENurseryResult UNurseryEconomySubsystem::CheckActionRequirements(UNurseryActionDataAsset* Action, AActor* TargetBaby) const
{
	if (!Action)
	{
		return ENurseryResult::InvalidRequest;
	}

	const UBabyStatTrackerSubsystem* Tracker = GetTracker();
	const bool bNeedsBaby = Action->StatDeltas.Num() > 0 || Action->MinTargetBabyStats.Num() > 0;
	if (bNeedsBaby && (!IsValid(TargetBaby) || !Tracker))
	{
		return ENurseryResult::NoTargetBaby;
	}

	for (const TPair<EBabyStatType, float>& Pair : Action->MinTargetBabyStats)
	{
		float Value = 0.f;
		if (!Tracker->GetBabyStat(TargetBaby, Pair.Key, Value))
		{
			return ENurseryResult::NoTargetBaby;
		}
		if (Value < Pair.Value)
		{
			return ENurseryResult::BabyStatTooLow;
		}
	}

	return CheckRequirements(Action->MinOverallHappiness, Action->RequiredTags, Action->CurrencyCost);
}

ENurseryResult UNurseryEconomySubsystem::PerformAction(UNurseryActionDataAsset* Action, AActor* TargetBaby)
{
	const ENurseryResult Check = CheckActionRequirements(Action, TargetBaby);
	if (Check != ENurseryResult::Success)
	{
		return Check;
	}

	if (!TrySpendCurrency(Action->CurrencyCost))
	{
		return ENurseryResult::NotEnoughCurrency;
	}

	if (UBabyStatTrackerSubsystem* Tracker = GetTracker())
	{
		for (const TPair<EBabyStatType, float>& Pair : Action->StatDeltas)
		{
			Tracker->ApplyStatDelta(TargetBaby, Pair.Key, Pair.Value);
		}
	}

	AddCurrency(Action->CurrencyReward);

	// Copy first: granting a tag can make a gate grant another one while we iterate.
	const FGameplayTagContainer TagsToGrant = Action->GrantedUnlockTags;
	for (const FGameplayTag& Tag : TagsToGrant)
	{
		GrantUnlockTag(Tag);
	}

	OnActionPerformed.Broadcast(Action, TargetBaby);
	return ENurseryResult::Success;
}

// ---------------------------------------------------------------- Items

ENurseryResult UNurseryEconomySubsystem::TryPurchaseItem(const FNurseryShopEntry& Entry)
{
	if (!Entry.ItemId.IsValid())
	{
		return ENurseryResult::InvalidRequest;
	}
	if (OwnedItems.Contains(Entry.ItemId))
	{
		return ENurseryResult::AlreadyOwned;
	}

	const ENurseryResult Check = CheckRequirements(Entry.MinOverallHappiness, Entry.RequiredTags, Entry.CurrencyCost);
	if (Check != ENurseryResult::Success)
	{
		return Check;
	}
	if (!TrySpendCurrency(Entry.CurrencyCost))
	{
		return ENurseryResult::NotEnoughCurrency;
	}

	OwnedItems.Add(Entry.ItemId);
	OnItemPurchased.Broadcast(Entry.ItemId);
	NotifyProgressChanged();
	return ENurseryResult::Success;
}

// ---------------------------------------------------------------- Upgrades

void UNurseryEconomySubsystem::RegisterUpgrade(UNurseryUpgradeDataAsset* Upgrade)
{
	if (Upgrade)
	{
		RegisteredUpgrades.AddUnique(Upgrade);
	}
}

int32 UNurseryEconomySubsystem::GetUpgradeLevel(UNurseryUpgradeDataAsset* Upgrade) const
{
	if (!Upgrade)
	{
		return 0;
	}
	const int32* Level = UpgradeLevels.Find(Upgrade->GetSaveKey());
	return Level ? *Level : 0;
}

int32 UNurseryEconomySubsystem::GetNextUpgradeCost(UNurseryUpgradeDataAsset* Upgrade) const
{
	return Upgrade ? Upgrade->GetCostForLevel(GetUpgradeLevel(Upgrade)) : 0;
}

ENurseryResult UNurseryEconomySubsystem::TryPurchaseUpgrade(UNurseryUpgradeDataAsset* Upgrade)
{
	if (!Upgrade)
	{
		return ENurseryResult::InvalidRequest;
	}

	const int32 Level = GetUpgradeLevel(Upgrade);
	if (Level >= Upgrade->MaxLevel)
	{
		return ENurseryResult::MaxLevelReached;
	}

	const int32 Cost = Upgrade->GetCostForLevel(Level);
	const ENurseryResult Check = CheckRequirements(Upgrade->RequiredOverallHappiness, Upgrade->RequiredTags, Cost);
	if (Check != ENurseryResult::Success)
	{
		return Check;
	}
	if (!TrySpendCurrency(Cost))
	{
		return ENurseryResult::NotEnoughCurrency;
	}

	RegisterUpgrade(Upgrade);
	UpgradeLevels.Add(Upgrade->GetSaveKey(), Level + 1);
	ApplyMoveSpeedToPlayer();
	OnUpgradePurchased.Broadcast(Upgrade, Level + 1);
	NotifyProgressChanged();
	return ENurseryResult::Success;
}

float UNurseryEconomySubsystem::GetTotalMoveSpeedBonus() const
{
	float Bonus = 0.f;
	for (const TObjectPtr<UNurseryUpgradeDataAsset>& Upgrade : RegisteredUpgrades)
	{
		if (Upgrade)
		{
			Bonus += Upgrade->GetSpeedBonusForLevel(GetUpgradeLevel(Upgrade.Get()));
		}
	}
	return Bonus;
}

void UNurseryEconomySubsystem::ApplyMoveSpeedToCharacter(ACharacter* Character)
{
	if (!IsValid(Character))
	{
		return;
	}
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// Base speed comes from the class defaults, so repeated calls never stack the bonus.
	const ACharacter* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>();
	const UCharacterMovementComponent* DefaultMovement = Defaults ? Defaults->GetCharacterMovement() : nullptr;
	const float BaseSpeed = DefaultMovement ? DefaultMovement->MaxWalkSpeed : Movement->MaxWalkSpeed;

	Movement->MaxWalkSpeed = BaseSpeed + GetTotalMoveSpeedBonus();
}

void UNurseryEconomySubsystem::ApplyMoveSpeedToPlayer()
{
	if (UWorld* World = GetWorld())
	{
		ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(World, 0);
		if (IsValid(PlayerCharacter))
		{
			LastSpeedCharacter = PlayerCharacter;
			ApplyMoveSpeedToCharacter(PlayerCharacter);
		}
	}
}

// ---------------------------------------------------------------- Persistence

FNurseryProgressSnapshot UNurseryEconomySubsystem::GetProgressSnapshot() const
{
	FNurseryProgressSnapshot Snapshot;
	Snapshot.Currency = Currency;
	for (const FGameplayTag& Tag : UnlockedTags)
	{
		Snapshot.UnlockedTags.Add(Tag.GetTagName());
	}
	for (const FPrimaryAssetId& ItemId : OwnedItems)
	{
		Snapshot.OwnedItems.Add(ItemId.ToString());
	}
	Snapshot.UpgradeLevels = UpgradeLevels;
	return Snapshot;
}

void UNurseryEconomySubsystem::ApplyProgressSnapshot(const FNurseryProgressSnapshot& Snapshot)
{
	Currency = FMath::Max(0, Snapshot.Currency);

	UnlockedTags.Reset();
	for (const FName& TagName : Snapshot.UnlockedTags)
	{
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, /*ErrorIfNotFound=*/false);
		if (Tag.IsValid())
		{
			UnlockedTags.AddTag(Tag);
		}
	}

	OwnedItems.Reset();
	for (const FString& ItemString : Snapshot.OwnedItems)
	{
		const FPrimaryAssetId ItemId = FPrimaryAssetId::FromString(ItemString);
		if (ItemId.IsValid())
		{
			OwnedItems.Add(ItemId);
		}
	}

	UpgradeLevels = Snapshot.UpgradeLevels;

	// Let listeners (HUD, gates) catch up with the loaded state.
	OnCurrencyChanged.Broadcast(Currency, 0);
	const FGameplayTagContainer TagsCopy = UnlockedTags;
	for (const FGameplayTag& Tag : TagsCopy)
	{
		OnUnlockTagGranted.Broadcast(Tag);
	}
	ApplyMoveSpeedToPlayer();
	NotifyProgressChanged();
}

FString UNurseryEconomySubsystem::ExportProgressToJson() const
{
	FString Json;
	const FNurseryProgressSnapshot Snapshot = GetProgressSnapshot();
	FJsonObjectConverter::UStructToJsonObjectString(Snapshot, Json);
	return Json;
}

bool UNurseryEconomySubsystem::ImportProgressFromJson(const FString& Json)
{
	FNurseryProgressSnapshot Snapshot;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Snapshot, 0, 0))
	{
		return false;
	}
	ApplyProgressSnapshot(Snapshot);
	return true;
}

void UNurseryEconomySubsystem::ResetProgress()
{
	ApplyProgressSnapshot(FNurseryProgressSnapshot());
}
