// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "NurseryMovable.generated.h"

/**
 * Interface "deplacable / vendable" utilisee par ANurseryPlacementManager (placement et mode construction).
 * Implementable en C++ (ANurseryItemBase) ou depuis un BP (Class Settings > Interfaces).
 * Si un acteur ne l'implemente pas, il n'est pas deplacable.
 */
UINTERFACE(BlueprintType, MinimalAPI)
class UNurseryMovable : public UInterface
{
	GENERATED_BODY()
};

class BABYGARDEN_API INurseryMovable
{
	GENERATED_BODY()

public:
	/** Faux = verrouille (ex: meuble impose par le tutoriel). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Nursery|Movable")
	bool CanBeMoved() const;
	virtual bool CanBeMoved_Implementation() const { return true; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Nursery|Movable")
	int32 GetBuyPrice() const;
	virtual int32 GetBuyPrice_Implementation() const { return 0; }

	/** Montant rembourse a la revente ou lors d'un remplacement. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Nursery|Movable")
	int32 GetSellValue() const;
	virtual int32 GetSellValue_Implementation() const { return 0; }

	/** Appele quand le joueur commence / finit de deplacer l'objet (ex: couper une interaction). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Nursery|Movable")
	void OnMoveStateChanged(bool bMoving);
	virtual void OnMoveStateChanged_Implementation(bool bMoving) {}
};
