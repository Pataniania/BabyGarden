// BabyGarden - Nursery system
#include "Nursery/UnlockableAreaActor.h"
#include "Nursery/BabyStatTrackerSubsystem.h"
#include "Nursery/NurseryDataAssets.h"
#include "Nursery/NurseryEconomySubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"

AUnlockableAreaActor::AUnlockableAreaActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BarrierMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrierMesh"));
	BarrierMesh->SetupAttachment(Root);
	BarrierMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BarrierCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("BarrierCollision"));
	BarrierCollision->SetupAttachment(Root);
	BarrierCollision->SetBoxExtent(FVector(150.f, 20.f, 150.f));
	BarrierCollision->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionZone = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionZone"));
	InteractionZone->SetupAttachment(Root);
	InteractionZone->SetBoxExtent(FVector(250.f, 200.f, 150.f));
	InteractionZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionZone->SetGenerateOverlapEvents(true);
}

void AUnlockableAreaActor::BeginPlay()
{
	Super::BeginPlay();

	if (UnlockData)
	{
		RequiredUnlockTag = UnlockData->UnlockTag;
		RequiredOverallHappiness = UnlockData->RequiredOverallHappiness;
		CurrencyCost = UnlockData->CurrencyCost;
		PrerequisiteTags = UnlockData->RequiredTags;
	}

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		Economy = GameInstance->GetSubsystem<UNurseryEconomySubsystem>();
		Tracker = GameInstance->GetSubsystem<UBabyStatTrackerSubsystem>();
	}

	if (Economy)
	{
		Economy->OnUnlockTagGranted.AddDynamic(this, &AUnlockableAreaActor::HandleUnlockTagGranted);
		Economy->OnProgressChanged.AddDynamic(this, &AUnlockableAreaActor::HandleProgressChanged);
	}
	if (Tracker)
	{
		Tracker->OnOverallHappinessChanged.AddDynamic(this, &AUnlockableAreaActor::HandleOverallHappinessChanged);
	}

	InteractionZone->OnComponentBeginOverlap.AddDynamic(this, &AUnlockableAreaActor::HandleZoneBeginOverlap);
	InteractionZone->OnComponentEndOverlap.AddDynamic(this, &AUnlockableAreaActor::HandleZoneEndOverlap);

	RefreshState(/*bForceEvents=*/true);
}

void AUnlockableAreaActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Economy)
	{
		Economy->OnUnlockTagGranted.RemoveDynamic(this, &AUnlockableAreaActor::HandleUnlockTagGranted);
		Economy->OnProgressChanged.RemoveDynamic(this, &AUnlockableAreaActor::HandleProgressChanged);
	}
	if (Tracker)
	{
		Tracker->OnOverallHappinessChanged.RemoveDynamic(this, &AUnlockableAreaActor::HandleOverallHappinessChanged);
	}

	Super::EndPlay(EndPlayReason);
}

ENurseryResult AUnlockableAreaActor::GetUnlockRequirementResult() const
{
	if (!Economy || !RequiredUnlockTag.IsValid())
	{
		return ENurseryResult::InvalidRequest;
	}
	if (Economy->HasUnlockTag(RequiredUnlockTag))
	{
		return ENurseryResult::AlreadyOwned;
	}
	return Economy->CheckRequirements(RequiredOverallHappiness, PrerequisiteTags, CurrencyCost);
}

ENurseryResult AUnlockableAreaActor::TryUnlock()
{
	const ENurseryResult Result = GetUnlockRequirementResult();
	if (Result != ENurseryResult::Success)
	{
		if (Result != ENurseryResult::AlreadyOwned)
		{
			OnUnlockDenied(Result);
		}
		return Result;
	}

	if (!Economy->TrySpendCurrency(CurrencyCost))
	{
		OnUnlockDenied(ENurseryResult::NotEnoughCurrency);
		return ENurseryResult::NotEnoughCurrency;
	}

	// Granting the tag fires OnUnlockTagGranted, which opens the gate (and every other gate sharing the tag).
	Economy->GrantUnlockTag(RequiredUnlockTag);
	return ENurseryResult::Success;
}

void AUnlockableAreaActor::HandleUnlockTagGranted(FGameplayTag Tag)
{
	RefreshState(false);
}

void AUnlockableAreaActor::HandleOverallHappinessChanged(float NewOverallHappiness)
{
	RefreshState(false);
}

void AUnlockableAreaActor::HandleProgressChanged()
{
	RefreshState(false);
}

void AUnlockableAreaActor::HandleZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		OnInteractionZoneEntered(Pawn);
	}
}

void AUnlockableAreaActor::HandleZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		OnInteractionZoneExited(Pawn);
	}
}

void AUnlockableAreaActor::RefreshState(bool bForceEvents)
{
	bool bShouldBeOpen = false;
	if (Economy && RequiredUnlockTag.IsValid())
	{
		// Auto unlock: free gates open by themselves once happiness / prerequisites are met.
		if (bAutoUnlockWhenRequirementsMet && CurrencyCost <= 0 && !Economy->HasUnlockTag(RequiredUnlockTag)
			&& Economy->CheckRequirements(RequiredOverallHappiness, PrerequisiteTags, 0) == ENurseryResult::Success)
		{
			Economy->GrantUnlockTag(RequiredUnlockTag);
		}
		bShouldBeOpen = Economy->HasUnlockTag(RequiredUnlockTag);
	}

	if (bForceEvents || bShouldBeOpen != bIsOpen)
	{
		SetGateOpen(bShouldBeOpen);
	}
}

void AUnlockableAreaActor::SetGateOpen(bool bOpen)
{
	bIsOpen = bOpen;

	BarrierCollision->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	BarrierMesh->SetVisibility(!(bOpen && bHideBarrierWhenOpen));

	for (AActor* Revealed : ActorsToReveal)
	{
		if (IsValid(Revealed))
		{
			const bool bShow = bOpen || !bHideRevealActorsWhileLocked;
			Revealed->SetActorHiddenInGame(!bShow);
			Revealed->SetActorEnableCollision(bShow);
		}
	}

	if (bOpen)
	{
		OnGateOpened();
	}
	else
	{
		OnGateClosed();
	}
}
