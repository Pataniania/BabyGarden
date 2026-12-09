// BabyGarden - Nursery system (local save)
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NurseryPersistenceSubsystem.generated.h"

class UNurseryEconomySubsystem;
class UNurserySaveGame;

/**
 * Loads the save at startup (applies progress to UNurseryEconomySubsystem), re-spawns the saved furniture after each
 * map load, and saves automatically whenever progress changes.
 * Placed furniture = every actor carrying the tag PlacedTag ("NurseryPlaced"); BP_PlacementManager adds it on placement.
 * Call SaveNow() after placing or selling furniture (BP_PlacementManager does it once you add the node).
 */
UCLASS()
class BABYGARDEN_API UNurseryPersistenceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Save")
	FString SlotName = TEXT("NurserySave");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Save")
	FName PlacedTag = TEXT("NurseryPlaced");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Save")
	bool bAutoSave = true;

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	bool SaveNow();

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	bool LoadNow();

	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	bool HasSave() const;

	/** Deletes the slot and resets progress (new game). */
	UFUNCTION(BlueprintCallable, Category = "Nursery|Save")
	void DeleteSaveAndReset();

private:
	UFUNCTION()
	void HandleProgressChanged();

	void HandlePostLoadMap(UWorld* World);
	void RestorePlacedItems(UWorld* World);

	UPROPERTY(Transient)
	TObjectPtr<UNurseryEconomySubsystem> Economy;

	UPROPERTY(Transient)
	TObjectPtr<UNurserySaveGame> Cached;

	FDelegateHandle PostLoadMapHandle;
	bool bApplying = false;
};
