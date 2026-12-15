// BabyGarden - Nursery system
#include "Nursery/BabyLifeComponent.h"
#include "Nursery/BabyStatsInterface.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"

UBabyLifeComponent::UBabyLifeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	PossibleNames = {
		FText::FromString(TEXT("Lila")),  FText::FromString(TEXT("Hugo")),  FText::FromString(TEXT("Jade")),
		FText::FromString(TEXT("Louis")), FText::FromString(TEXT("Alma")),  FText::FromString(TEXT("Leo")),
		FText::FromString(TEXT("Mila")),  FText::FromString(TEXT("Noah")),  FText::FromString(TEXT("Rose")),
		FText::FromString(TEXT("Theo")),  FText::FromString(TEXT("Zoe")),   FText::FromString(TEXT("Gabin"))
	};
}

void UBabyLifeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		Mesh = Owner->FindComponentByClass<UStaticMeshComponent>();
	}
	if (bRandomizeIdentity)
	{
		RollIdentity();
	}
	WigglePhase = FMath::FRandRange(0.f, 6.28f);
	CryTimer = FMath::FRandRange(2.f, 5.f);
}

void UBabyLifeComponent::RollIdentity()
{
	if (PossibleNames.Num() > 0)
	{
		BabyName = PossibleNames[FMath::RandRange(0, PossibleNames.Num() - 1)];
	}
	Personality = static_cast<EBabyPersonality>(FMath::RandRange(0, 4));

	HungerMult = SleepMult = HygieneMult = CryMult = 1.f;
	switch (Personality)
	{
	case EBabyPersonality::Calm:   HungerMult = 0.8f; SleepMult = 0.8f; HygieneMult = 0.8f; CryMult = 0.7f; break;
	case EBabyPersonality::Fussy:  HungerMult = 1.3f; SleepMult = 1.0f; HygieneMult = 1.1f; CryMult = 1.5f; break;
	case EBabyPersonality::Sleepy: SleepMult = 1.6f; break;
	case EBabyPersonality::Greedy: HungerMult = 1.6f; break;
	case EBabyPersonality::Messy:  HygieneMult = 1.6f; break;
	}
}

float UBabyLifeComponent::GetDecayMultiplier(EBabyStatType Need) const
{
	switch (Need)
	{
	case EBabyStatType::Hunger:      return HungerMult;
	case EBabyStatType::Sleepiness:  return SleepMult;
	case EBabyStatType::Cleanliness: return HygieneMult;
	default:                         return 1.f;
	}
}

float UBabyLifeComponent::ReadNeed(EBabyStatType Stat) const
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->GetClass()->ImplementsInterface(UBabyStatsInterface::StaticClass()))
	{
		return 100.f;
	}
	return FMath::Clamp(IBabyStatsInterface::Execute_GetBabyStat(Owner, Stat), 0.f, 100.f);
}

void UBabyLifeComponent::RefreshMood()
{
	const float Hunger = ReadNeed(EBabyStatType::Hunger);
	const float Sleep = ReadNeed(EBabyStatType::Sleepiness);
	const float Clean = ReadNeed(EBabyStatType::Cleanliness);
	Lowest = FMath::Min3(Hunger, Sleep, Clean);
	HappinessValue = (Hunger + Sleep + Clean) / 3.f;

	EBabyMood NewMood = EBabyMood::Content;
	if (Lowest < CryBelow)                     NewMood = EBabyMood::Crying;
	else if (Lowest < FussyBelow)              NewMood = EBabyMood::Fussy;
	else if (Lowest >= HappyAbove)             NewMood = EBabyMood::Happy;

	if (NewMood != Mood)
	{
		const EBabyMood Old = Mood;
		Mood = NewMood;
		OnMoodChanged.Broadcast(NewMood, Old);

		if (NewMood == EBabyMood::Happy && GiggleTimer <= 0.f && GiggleSound && GetOwner())
		{
			UGameplayStatics::PlaySoundAtLocation(this, GiggleSound, GetOwner()->GetActorLocation());
			GiggleTimer = GiggleCooldown;
		}
	}
}

void UBabyLifeComponent::UpdateCry(float DeltaTime)
{
	GiggleTimer = FMath::Max(0.f, GiggleTimer - DeltaTime);
	if (Mood != EBabyMood::Fussy && Mood != EBabyMood::Crying)
	{
		CryTimer = FMath::Max(CryTimer, 2.f);
		return;
	}

	// 0 at FussyBelow, 1 at 0 need.
	const float Urgency = FMath::Clamp(1.f - Lowest / FMath::Max(FussyBelow, 1.f), 0.f, 1.f);
	CryTimer -= DeltaTime * CryMult;
	if (CryTimer > 0.f)
	{
		return;
	}
	CryTimer = FMath::Lerp(CryIntervalMax, CryIntervalMin, Urgency) * FMath::FRandRange(0.8f, 1.2f);

	if (CrySound && GetOwner())
	{
		UGameplayStatics::PlaySoundAtLocation(this, CrySound, GetOwner()->GetActorLocation(), FMath::Lerp(0.5f, 1.f, Urgency));
	}
	OnCry.Broadcast(Urgency);
}

bool UBabyLifeComponent::CanMove() const
{
	const AActor* Owner = GetOwner();
	if (!bIdleMotion || !IsValid(Owner) || !IsValid(Mesh) || Mesh->IsSimulatingPhysics())
	{
		return false;
	}
	// Still while the player carries it; anywhere else (parent's arms, bed, station, floor) it can move.
	const AActor* AttachedTo = Owner->GetAttachParentActor();
	return !(AttachedTo && AttachedTo->IsA<APawn>());
}

void UBabyLifeComponent::UpdateMotion(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!CanMove())
	{
		LastWiggleRoll = 0.f;
		return;
	}

	// Wiggle: roll oscillation, applied as a difference so it never accumulates drift.
	float Amplitude = WiggleHappyDegrees * 0.5f;
	float Speed = 2.f;
	switch (Mood)
	{
	case EBabyMood::Happy:   Amplitude = WiggleHappyDegrees;   Speed = 3.f;  break;
	case EBabyMood::Content: Amplitude = WiggleHappyDegrees * 0.5f; Speed = 2.f; break;
	case EBabyMood::Fussy:   Amplitude = WiggleCryingDegrees * 0.5f; Speed = 5.f; break;
	case EBabyMood::Crying:  Amplitude = WiggleCryingDegrees;  Speed = 9.f;  break;
	}
	WigglePhase += DeltaTime * Speed;
	const float Roll = FMath::Sin(WigglePhase) * Amplitude;
	Owner->AddActorLocalRotation(FRotator(0.f, 0.f, Roll - LastWiggleRoll));
	LastWiggleRoll = Roll;

	// Turn toward the player when close.
	if (LookAtDistance > 0.f && Action != EIdleAction::Wander && Action != EIdleAction::LookAround && Mood != EBabyMood::Fussy && Mood != EBabyMood::Crying)
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector ToPlayer = Player->GetActorLocation() - Owner->GetActorLocation();
			if (ToPlayer.SizeSquared2D() < FMath::Square(LookAtDistance) && !ToPlayer.IsNearlyZero())
			{
				const float TargetYaw = ToPlayer.Rotation().Yaw;
				FRotator Current = Owner->GetActorRotation();
				Current.Yaw = FMath::FixedTurn(Current.Yaw, TargetYaw, TurnSpeed * DeltaTime);
				Owner->SetActorRotation(Current);
			}
		}
	}
}

bool UBabyLifeComponent::MoveToward(const FVector& Target, float DeltaTime, float StopDistance)
{
	AActor* Owner = GetOwner();
	FVector To = Target - Owner->GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	if (Dist <= StopDistance || CrawlSpeed <= 0.f)
	{
		return false;
	}
	const FVector Dir = To / Dist;
	FRotator Rot = Owner->GetActorRotation();
	Rot.Yaw = FMath::FixedTurn(Rot.Yaw, Dir.Rotation().Yaw, TurnSpeed * 2.f * DeltaTime);
	Owner->SetActorRotation(Rot);

	const float Step = FMath::Min(CrawlSpeed * DeltaTime, Dist - StopDistance);
	FHitResult Hit;
	Owner->AddActorWorldOffset(Dir * Step, true, &Hit);
	return !Hit.bBlockingHit;
}

void UBabyLifeComponent::UpdateBehaviour(float DeltaTime)
{
	AActor* Owner = GetOwner();
	const bool bFree = Owner->GetAttachParentActor() == nullptr;
	const bool bUpset = Mood == EBabyMood::Fussy || Mood == EBabyMood::Crying;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	// Remember where it was put down.
	if (bFree && !bHasHome)
	{
		HomeLocation = Owner->GetActorLocation();
		bHasHome = true;
		Action = EIdleAction::None;
		ActionTimer = FMath::FRandRange(1.f, 3.f);
	}
	else if (!bFree)
	{
		bHasHome = false;
	}

	// ---- Little hops (independent of the other behaviours) ----
	if (HopHeight > 0.f)
	{
		if (HopElapsed >= 0.f)
		{
			HopElapsed += DeltaTime;
			const float Alpha = FMath::Clamp(HopElapsed / HopDuration, 0.f, 1.f);
			const float Z = HopHeight * FMath::Sin(Alpha * PI);
			Owner->AddActorWorldOffset(FVector(0.f, 0.f, Z - LastHopZ));
			LastHopZ = Z;
			if (Alpha >= 1.f)
			{
				Owner->AddActorWorldOffset(FVector(0.f, 0.f, -LastHopZ));
				LastHopZ = 0.f;
				HopElapsed = -1.f;
			}
		}
		else
		{
			HopTimer -= DeltaTime;
			if (HopTimer <= 0.f)
			{
				HopElapsed = 0.f;
				switch (Mood)
				{
				case EBabyMood::Happy:   HopDuration = 0.45f; HopTimer = FMath::FRandRange(1.5f, 3.5f);  break;
				case EBabyMood::Content: HopDuration = 0.55f; HopTimer = FMath::FRandRange(3.f, 7.f); break;
				case EBabyMood::Fussy:   HopDuration = 0.4f;  HopTimer = FMath::FRandRange(3.f, 6.f);  break;
				case EBabyMood::Crying:  HopDuration = 0.3f;  HopTimer = FMath::FRandRange(0.8f, 2.f); break;
				}
			}
		}
	}

	// ---- Babble ----
	if (BabbleSound && !bUpset)
	{
		BabbleTimer -= DeltaTime;
		if (BabbleTimer <= 0.f)
		{
			BabbleTimer = FMath::FRandRange(8.f, 20.f);
			UGameplayStatics::PlaySoundAtLocation(this, BabbleSound, Owner->GetActorLocation(), 0.7f);
		}
	}

	if (!bFree)
	{
		return; // crawling / looking around only when it is free (not in arms, bed, station...)
	}

	// ---- Upset baby crawls toward the player to ask for attention ----
	if (bUpset && Player && ChaseRange > 0.f)
	{
		FVector To = Player->GetActorLocation() - Owner->GetActorLocation();
		To.Z = 0.f;
		const float Dist = To.Size();
		if (Dist < ChaseRange && Dist > ChaseStopDistance)
		{
			MoveToward(Player->GetActorLocation(), DeltaTime, ChaseStopDistance);
			Action = EIdleAction::None;
			return;
		}
	}

	// ---- Calm baby: wander around / look around ----
	ActionElapsed += DeltaTime;
	switch (Action)
	{
	case EIdleAction::None:
		ActionTimer -= DeltaTime;
		if (ActionTimer <= 0.f)
		{
			ActionElapsed = 0.f;
			if (WanderRadius > 0.f && CrawlSpeed > 0.f && FMath::FRand() < 0.6f)
			{
				const float Angle = FMath::FRandRange(0.f, 2.f * PI);
				const float Radius = FMath::FRandRange(WanderRadius * 0.3f, WanderRadius);
				WanderTarget = HomeLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
				Action = EIdleAction::Wander;
			}
			else
			{
				LookYaw = FMath::FRandRange(-180.f, 180.f);
				Action = EIdleAction::LookAround;
			}
		}
		break;

	case EIdleAction::Wander:
		if (!MoveToward(WanderTarget, DeltaTime, 8.f) || ActionElapsed > 12.f)
		{
			Action = EIdleAction::None;
			ActionTimer = FMath::FRandRange(3.f, 8.f);
		}
		break;

	case EIdleAction::LookAround:
		{
			FRotator Rot = Owner->GetActorRotation();
			Rot.Yaw = FMath::FixedTurn(Rot.Yaw, LookYaw, TurnSpeed * DeltaTime);
			Owner->SetActorRotation(Rot);
			if (ActionElapsed > 2.5f)
			{
				Action = EIdleAction::None;
				ActionTimer = FMath::FRandRange(2.f, 6.f);
			}
		}
		break;
	}
}

void UBabyLifeComponent::DrawLabel() const
{
#if ENABLE_DRAW_DEBUG
	const AActor* Owner = GetOwner();
	if (!bShowLabel || !IsValid(Owner) || !GetWorld())
	{
		return;
	}
	static const TCHAR* PersonalityNames[] = { TEXT("calm"), TEXT("fussy"), TEXT("sleepy"), TEXT("greedy"), TEXT("messy") };
	static const TCHAR* MoodNames[] = { TEXT("happy"), TEXT("content"), TEXT("fussy"), TEXT("crying") };
	const FString Text = FString::Printf(TEXT("%s - %s - %s"), *BabyName.ToString(),
		PersonalityNames[static_cast<int32>(Personality)], MoodNames[static_cast<int32>(Mood)]);
	const FColor Color = Mood == EBabyMood::Crying ? FColor::Red : (Mood == EBabyMood::Fussy ? FColor::Orange : FColor::White);
	DrawDebugString(GetWorld(), Owner->GetActorLocation() + FVector(0.f, 0.f, 90.f), Text, nullptr, Color, 0.f, true, 1.2f);
#endif
}

void UBabyLifeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	StatPollTimer -= DeltaTime;
	if (StatPollTimer <= 0.f)
	{
		StatPollTimer = 0.25f;
		RefreshMood();
	}
	UpdateCry(DeltaTime);

	// A dropped baby is simulating physics (BP OnFinishGrab). Let it land, then freeze it so it can crawl/wander.
	if (bIdleMotion && IsValid(Mesh) && Mesh->IsSimulatingPhysics())
	{
		const AActor* AttachedTo = GetOwner() ? GetOwner()->GetAttachParentActor() : nullptr;
		const bool bAtRest = Mesh->GetPhysicsLinearVelocity().SizeSquared() < 25.f && Mesh->GetPhysicsAngularVelocityInDegrees().SizeSquared() < 100.f;
		SettleTimer = (bAtRest && !AttachedTo) ? SettleTimer + DeltaTime : 0.f;
		if (SettleTimer >= 0.75f)
		{
			Mesh->SetSimulatePhysics(false);
			SettleTimer = 0.f;
		}
	}
	else
	{
		SettleTimer = 0.f;
	}

	UpdateMotion(DeltaTime);
	if (CanMove())
	{
		UpdateBehaviour(DeltaTime);
	}
	DrawLabel();
}
