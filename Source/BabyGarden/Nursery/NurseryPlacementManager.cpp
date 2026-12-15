// BabyGarden - Nursery system
#include "Nursery/NurseryPlacementManager.h"
#include "Nursery/NurseryEconomySubsystem.h"
#include "Nursery/NurseryMovable.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName BuyPriceName(TEXT("BuyPrice"));
	const FName SellFuncName(TEXT("GetEffectiveSellValue"));
}

ANurseryPlacementManager::ANurseryPlacementManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // actif uniquement pendant un placement
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GhostMat(
		TEXT("/Game/Materials/M_PlacementGhost.M_PlacementGhost"));
	if (GhostMat.Succeeded())
	{
		GhostMaterial = GhostMat.Object;
	}
}

void ANurseryPlacementManager::BeginPlay()
{
	Super::BeginPlay();

	// La touche de mode construction doit marcher meme quand le Tick est coupe.
	if (APlayerController* PC = GetPC())
	{
		EnableInput(PC);
		if (InputComponent)
		{
			InputComponent->BindKey(BuildModeKey, IE_Pressed, this, &ANurseryPlacementManager::ToggleBuildMode);
		}
	}
}

void ANurseryPlacementManager::EndPlay(const EEndPlayReason::Type Reason)
{
	DestroyGhost();
	Super::EndPlay(Reason);
}

// ---------- Helpers (sans cast) ----------

bool ANurseryPlacementManager::IsItem(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}
	const UClass* Class = Actor->GetClass();
	bool bIsItem;
	if (const bool* Found = ItemClassCache.Find(Class))
	{
		bIsItem = *Found;
	}
	else
	{
		// Interface INurseryMovable (cible) ou ancienne propriete BuyPrice (BP_ItemsBase, en attendant la migration).
		bIsItem = Class->ImplementsInterface(UNurseryMovable::StaticClass())
			|| Class->FindPropertyByName(BuyPriceName) != nullptr;
		ItemClassCache.Add(Class, bIsItem);
	}
	// Un objet verrouille (CanBeMoved faux) n'est pas selectionnable.
	if (bIsItem && Class->ImplementsInterface(UNurseryMovable::StaticClass()))
	{
		return INurseryMovable::Execute_CanBeMoved(const_cast<AActor*>(Actor));
	}
	return bIsItem;
}

int32 ANurseryPlacementManager::GetBuyPrice(const AActor* Item) const
{
	if (Item && Item->GetClass()->ImplementsInterface(UNurseryMovable::StaticClass()))
	{
		return INurseryMovable::Execute_GetBuyPrice(const_cast<AActor*>(Item));
	}
	if (Item)
	{
		if (const FIntProperty* Prop = CastField<FIntProperty>(Item->GetClass()->FindPropertyByName(BuyPriceName)))
		{
			return Prop->GetPropertyValue_InContainer(Item);
		}
	}
	return 0;
}

int32 ANurseryPlacementManager::GetSellValue(AActor* Item) const
{
	if (!Item)
	{
		return 0;
	}
	if (Item->GetClass()->ImplementsInterface(UNurseryMovable::StaticClass()))
	{
		return INurseryMovable::Execute_GetSellValue(Item);
	}
	if (UFunction* Func = Item->FindFunction(SellFuncName))
	{
		// Fonction BP : sortie int32 "Value" -> struct de parametres de 4 octets.
		struct { int32 Value = 0; } Params;
		if (Func->ParmsSize == sizeof(Params))
		{
			Item->ProcessEvent(Func, &Params);
			return Params.Value;
		}
	}
	return 0;
}

UNurseryEconomySubsystem* ANurseryPlacementManager::GetEconomy() const
{
	if (!CachedEconomy.IsValid())
	{
		if (const UGameInstance* GI = GetGameInstance())
		{
			CachedEconomy = GI->GetSubsystem<UNurseryEconomySubsystem>();
		}
	}
	return CachedEconomy.Get();
}

APlayerController* ANurseryPlacementManager::GetPC() const
{
	if (!CachedPC.IsValid())
	{
		CachedPC = UGameplayStatics::GetPlayerController(this, 0);
	}
	return CachedPC.Get();
}

// ---------- API ----------

void ANurseryPlacementManager::StartPlacement(TSubclassOf<AActor> NewClass)
{
	UWorld* World = GetWorld();
	if (!World || !NewClass)
	{
		return;
	}
	if (bMoving)
	{
		EndMove(true); // un deplacement en cours est annule proprement
	}
	DestroyGhost(); // un seul fantome a la fois (n'efface pas bPrepaid / SourceBox)

	ItemClass = NewClass;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GhostActor = World->SpawnActor<AActor>(NewClass, GetActorTransform(), Params);
	if (!GhostActor)
	{
		return;
	}
	GhostActor->SetActorEnableCollision(false);
	GhostActor->SetActorHiddenInGame(true); // visible apres le premier trace

	GhostMID = GhostMaterial ? UMaterialInstanceDynamic::Create(GhostMaterial, this) : nullptr;
	ApplyGhostLook(GhostActor);

	RotationYaw = 0.f;
	bColorDirty = true;
	bMoving = false;
	RefreshTickState();
	OnPlacementStarted.Broadcast(false);
}

void ANurseryPlacementManager::BeginBoxPlacement(AActor* Box, TSubclassOf<AActor> Furniture)
{
	bPrepaid = true;
	SourceBox = Box;
	StartPlacement(Furniture);
}

void ANurseryPlacementManager::RotateGhost()
{
	RotationYaw = FRotator::NormalizeAxis(RotationYaw + RotationStep);
}

void ANurseryPlacementManager::CancelPlacement()
{
	if (bMoving)
	{
		EndMove(true); // le meuble revient a sa place d'origine
		return;
	}
	DestroyGhost();
	HoveredItem = nullptr;
	SourceBox = nullptr;
	bPrepaid = false;
	RefreshTickState();
	OnPlacementEnded.Broadcast();
}

void ANurseryPlacementManager::SellHovered()
{
	if (bMoving && GhostActor)
	{
		AActor* Sold = GhostActor;
		if (UNurseryEconomySubsystem* Economy = GetEconomy())
		{
			Economy->AddCurrency(GetSellValue(Sold));
		}
		GhostActor = nullptr; // plus de fantome : EndMove ne restaure rien
		bMoving = false;
		GhostMID = nullptr;
		Sold->Destroy();
		HoveredItem = nullptr;
		RefreshTickState();
		OnPlacementEnded.Broadcast();
		return;
	}
	if (!IsValid(HoveredItem))
	{
		return;
	}
	if (UNurseryEconomySubsystem* Economy = GetEconomy())
	{
		Economy->AddCurrency(GetSellValue(HoveredItem));
	}
	HoveredItem->Destroy();
	HoveredItem = nullptr;
}

void ANurseryPlacementManager::ConfirmPlacement()
{
	if (bMoving)
	{
		if (bValid)
		{
			EndMove(false); // deplacement gratuit : on garde la nouvelle position
		}
		return;
	}
	UNurseryEconomySubsystem* Economy = GetEconomy();
	if (!bValid || !GhostActor || !ItemClass || !Economy)
	{
		return;
	}

	const int32 Price = GetBuyPrice(GhostActor);

	if (IsValid(HoveredItem)) // remplacement d'un meuble existant
	{
		const int32 Refund = GetSellValue(HoveredItem);
		if (!bPrepaid && Economy->GetCurrency() + Refund < Price)
		{
			return;
		}
		Economy->AddCurrency(Refund);
		HoveredItem->Destroy();
		HoveredItem = nullptr;
	}

	if (!bPrepaid && !Economy->TrySpendCurrency(Price))
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::Undefined;
	AActor* Placed = GetWorld()->SpawnActor<AActor>(ItemClass, GhostActor->GetActorTransform(), Params);
	if (Placed)
	{
		Placed->Tags.AddUnique(PlacedTag);
		OnItemPlaced.Broadcast(Placed);
	}
	ConsumeSourceBox();
	CancelPlacement();
}

void ANurseryPlacementManager::ConsumeSourceBox()
{
	if (IsValid(SourceBox))
	{
		SourceBox->Destroy();
	}
	SourceBox = nullptr;
	bPrepaid = false;
}

void ANurseryPlacementManager::DestroyGhost()
{
	if (GhostActor && !bMoving)
	{
		GhostActor->Destroy();
	}
	GhostActor = nullptr;
	GhostMID = nullptr;
	bValid = false;
}

// ---------- Tick (uniquement pendant un placement) ----------

void ANurseryPlacementManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = GetPC();
	if (!PC)
	{
		return;
	}
	if (GhostActor)
	{
		UpdateGhost(PC);
		PollInput(PC);
		UpdateHint();
	}
	else if (bBuildMode)
	{
		UpdateBuildHover(PC);
		PollBuildInput(PC);
		UpdateHint();
	}
}

void ANurseryPlacementManager::UpdateGhost(APlayerController* PC)
{
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(NurseryPlacement), false, this);
	Query.AddIgnoredActor(GhostActor);

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit, ViewLoc, ViewLoc + ViewRot.Vector() * MaxDistance, ECC_Visibility, Query);

	AActor* HitActor = bHit ? Hit.GetActor() : nullptr;
	HoveredItem = (!bMoving && IsItem(HitActor)) ? HitActor : nullptr; // pas de remplacement pendant un deplacement

	if (!bHit)
	{
		GhostActor->SetActorHiddenInGame(true);
		SetValid(false);
		return;
	}
	GhostActor->SetActorHiddenInGame(false);

	FVector Location = Hit.ImpactPoint;
	FRotator Rotation(0.f, RotationYaw, 0.f);
	if (HoveredItem)
	{
		Location = HoveredItem->GetActorLocation();
		Rotation = HoveredItem->GetActorRotation();
	}
	else if (GridSize > KINDA_SMALL_NUMBER)
	{
		Location.X = FMath::GridSnap(Location.X, GridSize);
		Location.Y = FMath::GridSnap(Location.Y, GridSize);
	}
	GhostActor->SetActorLocationAndRotation(Location, Rotation);

	SetValid(HoveredItem != nullptr || Hit.ImpactNormal.Z > MinNormalZ);
}

void ANurseryPlacementManager::SetValid(bool bNewValid)
{
	if (bNewValid == bValid && !bColorDirty)
	{
		return;
	}
	bValid = bNewValid;
	bColorDirty = false;
	if (GhostMID)
	{
		GhostMID->SetVectorParameterValue(GhostColorParam, bValid ? ValidColor : InvalidColor);
	}
}

void ANurseryPlacementManager::PollInput(APlayerController* PC)
{
	// Meme ordre que l'ancien BP. Chaque action peut detruire le fantome : on s'arrete alors.
	if (PC->WasInputKeyJustPressed(ConfirmKey)) { ConfirmPlacement(); if (!GhostActor) return; }
	if (PC->WasInputKeyJustPressed(RotateKey)) { RotateGhost(); }
	if (PC->WasInputKeyJustPressed(SellKey)) { SellHovered(); }
	if (PC->WasInputKeyJustPressed(CancelKey)) { CancelPlacement(); }
}


// ---------- Mode construction ----------

void ANurseryPlacementManager::ToggleBuildMode()
{
	SetBuildMode(!bBuildMode);
}

void ANurseryPlacementManager::SetBuildAllowed(bool bAllowed)
{
	bBuildAllowed = bAllowed;
	if (!bAllowed)
	{
		SetBuildMode(false);
	}
}

void ANurseryPlacementManager::SetBuildMode(bool bActive)
{
	if (bActive == bBuildMode || (bActive && !bBuildAllowed))
	{
		return;
	}
	if (!bActive && GhostActor)
	{
		CancelPlacement(); // sortir du mode annule le placement / deplacement en cours
	}
	bBuildMode = bActive;
	HoveredItem = nullptr;
	RefreshTickState();
	OnBuildModeChanged.Broadcast(bBuildMode);
}

void ANurseryPlacementManager::RefreshTickState()
{
	SetActorTickEnabled(GhostActor != nullptr || bBuildMode);
	UpdateHint();
}

FString ANurseryPlacementManager::KeyLabel(const FKey& Key)
{
	if (Key == EKeys::LeftMouseButton)  { return TEXT("Clic gauche"); }
	if (Key == EKeys::RightMouseButton) { return TEXT("Clic droit"); }
	return Key.GetDisplayName().ToString();
}

void ANurseryPlacementManager::UpdateHint()
{
	FString Text;
	if (GhostActor)
	{
		Text = FString::Printf(TEXT("[%s] Poser  \u00B7  [%s] Pivoter"), *KeyLabel(ConfirmKey), *KeyLabel(RotateKey));
		if (bMoving || IsValid(HoveredItem))
		{
			Text += FString::Printf(TEXT("  \u00B7  [%s] Vendre"), *KeyLabel(SellKey));
		}
		Text += FString::Printf(TEXT("  \u00B7  [%s] %s"), *KeyLabel(CancelKey), bMoving ? TEXT("Annuler") : TEXT("Quitter"));
	}
	else if (bBuildMode)
	{
		if (IsValid(HoveredItem))
		{
			Text = FString::Printf(TEXT("[%s] D\u00E9placer  \u00B7  [%s] Vendre  \u00B7  [%s] Quitter"),
				*KeyLabel(SelectKey), *KeyLabel(SellKey), *KeyLabel(BuildModeKey));
		}
		else
		{
			Text = FString::Printf(TEXT("Mode construction  \u00B7  Visez un meuble  \u00B7  [%s] Quitter"), *KeyLabel(BuildModeKey));
		}
	}

	if (!CurrentHint.ToString().Equals(Text))
	{
		CurrentHint = FText::FromString(Text);
		OnHintChanged.Broadcast(CurrentHint);
	}
}

void ANurseryPlacementManager::UpdateBuildHover(APlayerController* PC)
{
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(NurseryBuildHover), false, this);
	FHitResult Hit;
	AActor* HitActor = nullptr;
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLoc, ViewLoc + ViewRot.Vector() * MaxDistance, ECC_Visibility, Query))
	{
		HitActor = Hit.GetActor();
	}
	AActor* NewHover = IsItem(HitActor) ? HitActor : nullptr;
	if (NewHover == HoveredItem)
	{
		return;
	}
	HoveredItem = NewHover; // le surlignage est gere par WBP_MainHUD (ApplyTarget) comme pour les autres objets
}

void ANurseryPlacementManager::PollBuildInput(APlayerController* PC)
{
	if (PC->WasInputKeyJustPressed(SelectKey) && IsValid(HoveredItem))
	{
		BeginMove(HoveredItem);
	}
	else if (PC->WasInputKeyJustPressed(SellKey))
	{
		SellHovered();
	}
}

void ANurseryPlacementManager::BeginMove(AActor* Item)
{
	if (!Item || GhostActor)
	{
		return;
	}
	bMoving = true;
	GhostActor = Item;
	ItemClass = Item->GetClass();
	MoveOrigin = Item->GetActorTransform();
	RotationYaw = Item->GetActorRotation().Yaw;
	HoveredItem = nullptr;

	if (Item->GetClass()->ImplementsInterface(UNurseryMovable::StaticClass()))
	{
		INurseryMovable::Execute_OnMoveStateChanged(Item, true);
	}
	Item->SetActorEnableCollision(false);
	GhostMID = GhostMaterial ? UMaterialInstanceDynamic::Create(GhostMaterial, this) : nullptr;
	ApplyGhostLook(Item);
	bColorDirty = true;
	RefreshTickState();
	OnPlacementStarted.Broadcast(true);
}

void ANurseryPlacementManager::EndMove(bool bRestore)
{
	AActor* Item = GhostActor;
	if (Item)
	{
		ClearGhostLook(Item);
		if (bRestore)
		{
			Item->SetActorTransform(MoveOrigin);
		}
		Item->SetActorHiddenInGame(false);
		Item->SetActorEnableCollision(true);
		if (Item->GetClass()->ImplementsInterface(UNurseryMovable::StaticClass()))
		{
			INurseryMovable::Execute_OnMoveStateChanged(Item, false);
		}
	}
	GhostActor = nullptr;
	GhostMID = nullptr;
	bMoving = false;
	bValid = false;
	RefreshTickState();
	OnPlacementEnded.Broadcast();
}

// ---------- Aspect du fantome ----------

void ANurseryPlacementManager::ApplyGhostLook(AActor* Target)
{
	if (!Target || !GhostMID)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> Meshes(Target);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetOverlayMaterial(GhostMID);
	}
}

void ANurseryPlacementManager::ClearGhostLook(AActor* Target)
{
	if (!Target)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> Meshes(Target);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetOverlayMaterial(nullptr);
	}
}
