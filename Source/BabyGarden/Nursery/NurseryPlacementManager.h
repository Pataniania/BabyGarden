// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "NurseryPlacementManager.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNurseryEconomySubsystem;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNurseryItemPlaced, AActor*, PlacedActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNurseryPlacementEnded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNurseryPlacementStarted, bool, bIsMove);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNurseryBuildModeChanged, bool, bActive);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNurseryHintChanged, const FText&, Hint);

/**
 * Remplace BP_PlacementManager. Un seul acteur dans le niveau.
 * - Fantome qui suit le regard (trace Visibility), snap grille, rotation par pas.
 * - Survol d'un meuble existant = remplacement (rembourse la revente) ; touche vente = vendre.
 * - Boite prepayee : BeginBoxPlacement (pas de paiement, la boite est detruite au placement).
 * - Aucun cast : un meuble est reconnu par la presence de la propriete BuyPrice (BP_ItemsBase),
 *   lue par reflexion (cache par classe). Le Tick n'est actif que pendant un placement.
 */
UCLASS()
class BABYGARDEN_API ANurseryPlacementManager : public AActor
{
	GENERATED_BODY()

public:
	ANurseryPlacementManager();

	/** Placement payant d'un meuble (boutique). */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	void StartPlacement(TSubclassOf<AActor> NewClass);

	/** Placement prepaye depuis une boite de livraison : Box est detruite une fois le meuble pose. */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	void BeginBoxPlacement(AActor* Box, TSubclassOf<AActor> Furniture);

	UFUNCTION(BlueprintCallable, Category = "Placement")
	void RotateGhost();

	UFUNCTION(BlueprintCallable, Category = "Placement")
	void ConfirmPlacement();

	UFUNCTION(BlueprintCallable, Category = "Placement")
	void CancelPlacement();

	UFUNCTION(BlueprintCallable, Category = "Placement")
	void SellHovered();

	/** Mode construction : clic gauche sur un meuble vise = le deplacer (gratuit). */
	UFUNCTION(BlueprintCallable, Category = "Placement|Build")
	void SetBuildMode(bool bActive);

	UFUNCTION(BlueprintCallable, Category = "Placement|Build")
	void ToggleBuildMode();

	UFUNCTION(BlueprintPure, Category = "Placement|Build")
	bool IsBuildMode() const { return bBuildMode; }

	/** Autorise le mode construction (faux pendant le service). Sortir du mode si on l'interdit. */
	UFUNCTION(BlueprintCallable, Category = "Placement|Build")
	void SetBuildAllowed(bool bAllowed);

	UFUNCTION(BlueprintPure, Category = "Placement|Build")
	bool IsBuildAllowed() const { return bBuildAllowed; }

	/** Texte d'aide courant (vide = rien a afficher). */
	UFUNCTION(BlueprintPure, Category = "Placement|Hint")
	FText GetCurrentHint() const { return CurrentHint; }

	/** Vrai si le fantome est un meuble deja pose en cours de deplacement. */
	UFUNCTION(BlueprintPure, Category = "Placement|Build")
	bool IsMoving() const { return bMoving; }

	UFUNCTION(BlueprintPure, Category = "Placement")
	bool IsPlacing() const { return GhostActor != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Placement")
	bool IsPlacementValid() const { return bValid; }

	UPROPERTY(BlueprintAssignable, Category = "Placement")
	FOnNurseryItemPlaced OnItemPlaced;

	UPROPERTY(BlueprintAssignable, Category = "Placement")
	FOnNurseryPlacementEnded OnPlacementEnded;

	/** bIsMove = deplacement d'un meuble existant (sinon achat). Sert a afficher le HUD des touches. */
	UPROPERTY(BlueprintAssignable, Category = "Placement")
	FOnNurseryPlacementStarted OnPlacementStarted;

	UPROPERTY(BlueprintAssignable, Category = "Placement|Build")
	FOnNurseryBuildModeChanged OnBuildModeChanged;

	/** Diffuse l'aide des touches (HUD, centre de l'ecran). Texte vide = masquer. */
	UPROPERTY(BlueprintAssignable, Category = "Placement|Hint")
	FOnNurseryHintChanged OnHintChanged;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	float GridSize = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	float MaxDistance = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	float RotationStep = 90.f;

	/** Composante Z minimale de la normale pour accepter un sol. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	float MinNormalZ = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey ConfirmKey = EKeys::LeftMouseButton;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey RotateKey = EKeys::R;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey SellKey = EKeys::X;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey CancelKey = EKeys::RightMouseButton;

	/** Entre / sort du mode construction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey BuildModeKey = EKeys::C;

	/** Selectionne le meuble vise en mode construction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Input")
	FKey SelectKey = EKeys::LeftMouseButton;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Visual")
	TObjectPtr<UMaterialInterface> GhostMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Visual")
	FName GhostColorParam = TEXT("GhostColor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Visual")
	FLinearColor ValidColor = FLinearColor(0.1f, 0.9f, 0.2f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement|Visual")
	FLinearColor InvalidColor = FLinearColor(0.95f, 0.1f, 0.1f, 1.f);

	/** Tag ajoute aux meubles poses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	FName PlacedTag = TEXT("NurseryPlaced");

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool IsItem(const AActor* Actor) const;
	int32 GetBuyPrice(const AActor* Item) const;
	int32 GetSellValue(AActor* Item) const;
	UNurseryEconomySubsystem* GetEconomy() const;
	APlayerController* GetPC() const;

	void UpdateGhost(APlayerController* PC);
	void PollInput(APlayerController* PC);
	void UpdateBuildHover(APlayerController* PC);
	void PollBuildInput(APlayerController* PC);
	void BeginMove(AActor* Item);
	void EndMove(bool bRestore);
	void ApplyGhostLook(AActor* Target);
	void ClearGhostLook(AActor* Target);
	void RefreshTickState();
	void UpdateHint();
	static FString KeyLabel(const FKey& Key);
	void SetValid(bool bNewValid);
	void DestroyGhost();
	void ConsumeSourceBox();

	UPROPERTY(Transient) TObjectPtr<AActor> GhostActor;
	UPROPERTY(Transient) TSubclassOf<AActor> ItemClass;
	UPROPERTY(Transient) TObjectPtr<AActor> HoveredItem;
	UPROPERTY(Transient) TObjectPtr<AActor> SourceBox;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GhostMID;

	FTransform MoveOrigin;
	bool bBuildMode = false;
	bool bMoving = false;
	bool bBuildAllowed = true;
	FText CurrentHint;

	float RotationYaw = 0.f;
	bool bValid = false;
	bool bColorDirty = true;
	bool bPrepaid = false;

	mutable TMap<TWeakObjectPtr<const UClass>, bool> ItemClassCache;
	mutable TWeakObjectPtr<UNurseryEconomySubsystem> CachedEconomy;
	mutable TWeakObjectPtr<APlayerController> CachedPC;
};
