// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Nursery/NurseryMovable.h"
#include "NurseryItemBase.generated.h"

/**
 * Classe parente commune des objets de la creche (lit, table a langer, chauffe-biberon, meubles...).
 * Volontairement SANS composant par defaut : les BP enfants gardent leurs propres composants.
 * Implemente INurseryMovable : prix d'achat, valeur de revente, verrouillage.
 */
UCLASS(Abstract, Blueprintable)
class BABYGARDEN_API ANurseryItemBase : public AActor, public INurseryMovable
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Item")
	FText ItemDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Item", meta = (ClampMin = "0"))
	int32 ItemBuyPrice = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Item", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ItemSellRatio = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery|Item")
	bool bMovable = true;

	// INurseryMovable
	virtual bool CanBeMoved_Implementation() const override { return bMovable; }
	virtual int32 GetBuyPrice_Implementation() const override { return ItemBuyPrice; }
	virtual int32 GetSellValue_Implementation() const override { return FMath::RoundToInt(ItemBuyPrice * ItemSellRatio); }
};
