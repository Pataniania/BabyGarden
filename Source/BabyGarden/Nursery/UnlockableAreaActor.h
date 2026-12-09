// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Nursery/BabyStatTypes.h"
#include "UnlockableAreaActor.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class UBabyStatTrackerSubsystem;
class UNurseryEconomySubsystem;
class UNurseryUnlockDataAsset;

/**
 * Placeable barrier (door, fence, nursery zone). It is OPEN while the economy subsystem holds RequiredUnlockTag.
 *
 *  - Auto unlock: when bAutoUnlockWhenRequirementsMet is on and CurrencyCost == 0, the gate grants its own tag
 *    as soon as overall happiness and prerequisite tags are met (it listens to OnOverallHappinessChanged).
 *  - Paid unlock: with CurrencyCost > 0 the player calls TryUnlock() (from your interaction code / HUD button).
 *  - Open = barrier collision off, barrier mesh hidden, ActorsToReveal shown and collidable.
 *  - Barrier collision only affects navigation if the NavMesh is set to Dynamic runtime generation.
 *
 * Subclass it in Blueprint (BP_UnlockableAreaGate) to add animation through OnGateOpened / OnGateClosed.
 */
UCLASS(Blueprintable)
class BABYGARDEN_API AUnlockableAreaActor : public AActor
{
	GENERATED_BODY()

public:
	AUnlockableAreaActor();

	// ---- Configuration ----
	/** Optional. When set, tag / happiness / cost / prerequisites below are overwritten from this asset at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	TObjectPtr<UNurseryUnlockDataAsset> UnlockData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	FGameplayTag RequiredUnlockTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock", meta = (ClampMin = "0", ClampMax = "100"))
	float RequiredOverallHappiness = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock", meta = (ClampMin = "0"))
	int32 CurrencyCost = 0;

	/** Other unlock tags that must be granted before this gate can be unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	FGameplayTagContainer PrerequisiteTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	bool bAutoUnlockWhenRequirementsMet = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	bool bHideBarrierWhenOpen = true;

	/** Actors of the area behind the gate: hidden and non-colliding while locked, revealed when open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	TArray<TObjectPtr<AActor>> ActorsToReveal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Unlock")
	bool bHideRevealActorsWhileLocked = true;

	// ---- Components ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** Visual of the barrier. Assign a mesh in the Blueprint / in the level. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BarrierMesh;

	/** Blocks the player while the gate is closed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BarrierCollision;

	/** Overlap zone used to tell the HUD that the player can interact with the gate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionZone;

	// ---- API ----
	UFUNCTION(BlueprintCallable, Category = "Unlock")
	bool IsOpen() const { return bIsOpen; }

	/** Success when the requirements (happiness, tags, cost) are met right now. AlreadyOwned when already open. */
	UFUNCTION(BlueprintCallable, Category = "Unlock")
	ENurseryResult GetUnlockRequirementResult() const;

	/** Pays CurrencyCost and grants RequiredUnlockTag if the requirements are met. */
	UFUNCTION(BlueprintCallable, Category = "Unlock")
	ENurseryResult TryUnlock();

	// ---- Blueprint events ----
	UFUNCTION(BlueprintImplementableEvent, Category = "Unlock")
	void OnGateOpened();

	UFUNCTION(BlueprintImplementableEvent, Category = "Unlock")
	void OnGateClosed();

	UFUNCTION(BlueprintImplementableEvent, Category = "Unlock")
	void OnUnlockDenied(ENurseryResult Reason);

	/** A pawn entered / left the interaction zone: show or hide your "Unlock for X coins" prompt. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Unlock")
	void OnInteractionZoneEntered(APawn* Pawn);

	UFUNCTION(BlueprintImplementableEvent, Category = "Unlock")
	void OnInteractionZoneExited(APawn* Pawn);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleUnlockTagGranted(FGameplayTag Tag);

	UFUNCTION()
	void HandleOverallHappinessChanged(float NewOverallHappiness);

	UFUNCTION()
	void HandleProgressChanged();

	UFUNCTION()
	void HandleZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void RefreshState(bool bForceEvents);
	void SetGateOpen(bool bOpen);

	UPROPERTY(Transient)
	TObjectPtr<UNurseryEconomySubsystem> Economy;

	UPROPERTY(Transient)
	TObjectPtr<UBabyStatTrackerSubsystem> Tracker;

	bool bIsOpen = false;
};
