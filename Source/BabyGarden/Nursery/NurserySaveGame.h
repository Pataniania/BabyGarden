// BabyGarden - Nursery system (local save, no PlayFab)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Nursery/NurseryEconomySubsystem.h"
#include "NurserySaveGame.generated.h"

class AActor;

/** One piece of furniture placed in the nursery. */
USTRUCT(BlueprintType)
struct BABYGARDEN_API FNurseryPlacedItem
{
	GENERATED_BODY()

	/** Item Blueprint class (e.g. BP_Furn_ChangingTable_T2). The tier is part of the class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placed")
	TSoftClassPtr<AActor> ItemClass;

	/** Informational copy of the Tier variable of the item (read by reflection when saving). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placed")
	int32 Tier = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placed")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placed")
	FRotator Rotation = FRotator::ZeroRotator;
};

/** Native save game: currency, unlocked perks (upgrade levels), opened zones (tags), owned items, placed furniture. */
UCLASS()
class BABYGARDEN_API UNurserySaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	int32 SaveVersion = 1;

	/** Currency, UnlockedTags (zones), OwnedItems, UpgradeLevels (perks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	FNurseryProgressSnapshot Progress;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	TArray<FNurseryPlacedItem> PlacedItems;
};
