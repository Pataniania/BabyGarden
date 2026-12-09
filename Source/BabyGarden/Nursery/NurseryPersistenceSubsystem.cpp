// BabyGarden - Nursery system
#include "Nursery/NurseryPersistenceSubsystem.h"
#include "Nursery/NurserySaveGame.h"
#include "Nursery/NurseryEconomySubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

void UNurseryPersistenceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UNurseryEconomySubsystem>();
	Super::Initialize(Collection);

	Economy = GetGameInstance()->GetSubsystem<UNurseryEconomySubsystem>();
	if (Economy)
	{
		Economy->OnProgressChanged.AddDynamic(this, &UNurseryPersistenceSubsystem::HandleProgressChanged);
	}

	LoadNow();
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNurseryPersistenceSubsystem::HandlePostLoadMap);
}

void UNurseryPersistenceSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (Economy)
	{
		Economy->OnProgressChanged.RemoveDynamic(this, &UNurseryPersistenceSubsystem::HandleProgressChanged);
	}
	Super::Deinitialize();
}

bool UNurseryPersistenceSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

bool UNurseryPersistenceSubsystem::LoadNow()
{
	if (!Economy || !HasSave())
	{
		return false;
	}
	Cached = Cast<UNurserySaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Cached)
	{
		return false;
	}
	TGuardValue<bool> Guard(bApplying, true);
	Economy->ApplyProgressSnapshot(Cached->Progress);
	return true;
}

bool UNurseryPersistenceSubsystem::SaveNow()
{
	if (!Economy)
	{
		return false;
	}
	UNurserySaveGame* Save = Cached ? Cached.Get() : Cast<UNurserySaveGame>(UGameplayStatics::CreateSaveGameObject(UNurserySaveGame::StaticClass()));
	Cached = Save;
	Save->Progress = Economy->GetProgressSnapshot();

	// Placed furniture is only collected from the current world; if there is none (menu map) keep what was saved.
	if (UWorld* World = GetGameInstance()->GetWorld())
	{
		if (World->IsGameWorld())
		{
			Save->PlacedItems.Reset();
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Actor = *It;
				if (!IsValid(Actor) || !Actor->ActorHasTag(PlacedTag))
				{
					continue;
				}
				FNurseryPlacedItem Item;
				Item.ItemClass = Actor->GetClass();
				Item.Location = Actor->GetActorLocation();
				Item.Rotation = Actor->GetActorRotation();
				if (const FIntProperty* TierProp = CastField<FIntProperty>(Actor->GetClass()->FindPropertyByName(TEXT("Tier"))))
				{
					Item.Tier = TierProp->GetPropertyValue_InContainer(Actor);
				}
				Save->PlacedItems.Add(Item);
			}
		}
	}
	return UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
}

void UNurseryPersistenceSubsystem::DeleteSaveAndReset()
{
	UGameplayStatics::DeleteGameInSlot(SlotName, 0);
	Cached = nullptr;
	if (Economy)
	{
		TGuardValue<bool> Guard(bApplying, true);
		Economy->ResetProgress();
	}
}

void UNurseryPersistenceSubsystem::HandleProgressChanged()
{
	if (bAutoSave && !bApplying)
	{
		SaveNow();
	}
}

void UNurseryPersistenceSubsystem::HandlePostLoadMap(UWorld* World)
{
	RestorePlacedItems(World);
}

void UNurseryPersistenceSubsystem::RestorePlacedItems(UWorld* World)
{
	if (!World || !World->IsGameWorld() || !Cached)
	{
		return;
	}
	for (const FNurseryPlacedItem& Item : Cached->PlacedItems)
	{
		if (UClass* Class = Item.ItemClass.LoadSynchronous())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AActor* Spawned = World->SpawnActor<AActor>(Class, Item.Location, Item.Rotation, Params))
			{
				Spawned->Tags.AddUnique(PlacedTag);
			}
		}
	}
}
