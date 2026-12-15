// BabyGarden - Nursery system
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Nursery/BabyStatTypes.h"
#include "BabyLifeComponent.generated.h"

class USoundBase;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EBabyPersonality : uint8
{
	Calm    UMETA(DisplayName = "Calm"),
	Fussy   UMETA(DisplayName = "Fussy"),
	Sleepy  UMETA(DisplayName = "Sleepy"),
	Greedy  UMETA(DisplayName = "Greedy"),
	Messy   UMETA(DisplayName = "Messy")
};

UENUM(BlueprintType)
enum class EBabyMood : uint8
{
	Happy   UMETA(DisplayName = "Happy"),
	Content UMETA(DisplayName = "Content"),
	Fussy   UMETA(DisplayName = "Fussy"),
	Crying  UMETA(DisplayName = "Crying")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBabyMoodChanged, EBabyMood, NewMood, EBabyMood, OldMood);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBabyCry, float, Urgency01);

/**
 * Makes a baby feel alive. Add it to BP_BabyBase (the owner must implement IBabyStatsInterface).
 *  - Personality: random name + personality that scales how fast each need decays (read the multipliers
 *    in your decay code) and how often the baby cries.
 *  - Mood: derived from the needs (Happy / Content / Fussy / Crying), with an event on change.
 *  - Sounds: cry (more often when the need is worse) and giggle when the baby becomes happy.
 *  - Idle motion: the baby wiggles (more when upset) and turns toward the player when close.
 *    Motion is skipped while the baby is held, attached somewhere (bed, station) or simulating physics.
 */
UCLASS(ClassGroup = (Nursery), meta = (BlueprintSpawnableComponent))
class BABYGARDEN_API UBabyLifeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabyLifeComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Identity ----
	UPROPERTY(BlueprintReadOnly, Category = "Baby|Life")
	FText BabyName;

	UPROPERTY(BlueprintReadOnly, Category = "Baby|Life")
	EBabyPersonality Personality = EBabyPersonality::Calm;

	UPROPERTY(BlueprintReadOnly, Category = "Baby|Life")
	EBabyMood Mood = EBabyMood::Content;

	/** Random personality / name are rolled at BeginPlay unless this is off (then set Personality yourself). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life")
	bool bRandomizeIdentity = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life")
	TArray<FText> PossibleNames;

	/** Multiplier to apply to the decay of a need (Hunger / Sleepiness / Cleanliness). 1 for anything else. */
	UFUNCTION(BlueprintPure, Category = "Baby|Life")
	float GetDecayMultiplier(EBabyStatType Need) const;

	UFUNCTION(BlueprintPure, Category = "Baby|Life")
	float GetHungerDecayMultiplier() const { return GetDecayMultiplier(EBabyStatType::Hunger); }

	UFUNCTION(BlueprintPure, Category = "Baby|Life")
	float GetSleepDecayMultiplier() const { return GetDecayMultiplier(EBabyStatType::Sleepiness); }

	UFUNCTION(BlueprintPure, Category = "Baby|Life")
	float GetHygieneDecayMultiplier() const { return GetDecayMultiplier(EBabyStatType::Cleanliness); }

	// ---- Events ----
	UPROPERTY(BlueprintAssignable, Category = "Baby|Life")
	FOnBabyMoodChanged OnMoodChanged;

	/** Fired each time the baby cries (Urgency01: 0 = barely fussy, 1 = desperate). */
	UPROPERTY(BlueprintAssignable, Category = "Baby|Life")
	FOnBabyCry OnCry;

	// ---- Sounds (leave empty to disable) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound")
	TObjectPtr<USoundBase> CrySound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound")
	TObjectPtr<USoundBase> GiggleSound;

	/** Seconds between cries when the baby is only fussy / when it is desperate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound", meta = (ClampMin = "0.5"))
	float CryIntervalMax = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound", meta = (ClampMin = "0.5"))
	float CryIntervalMin = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound", meta = (ClampMin = "0.0"))
	float GiggleCooldown = 20.f;

	// ---- Mood thresholds (0..100, lowest need) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Mood")
	float CryBelow = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Mood")
	float FussyBelow = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Mood")
	float HappyAbove = 80.f;

	/** Draws "Name - personality - mood" above the baby (editor / development builds only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Debug")
	bool bShowLabel = true;

	// ---- Idle motion ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Motion")
	bool bIdleMotion = true;

	/** Roll wiggle amplitude (degrees) when happy / when crying. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Motion")
	float WiggleHappyDegrees = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Motion")
	float WiggleCryingDegrees = 18.f;

	/** The baby turns toward the player when closer than this (cm). 0 disables. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Motion")
	float LookAtDistance = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Motion")
	float TurnSpeed = 90.f;

	// ---- Behaviours when nobody takes care of it (only when the baby is free, not attached) ----
	/** Crawl speed (cm/s) for wandering and chasing the player. 0 = never crawls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Behaviour", meta = (ClampMin = "0.0"))
	float CrawlSpeed = 70.f;

	/** The baby wanders to random spots within this radius of where it was put down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Behaviour", meta = (ClampMin = "0.0"))
	float WanderRadius = 180.f;

	/** A fussy or crying baby crawls toward the player when closer than this (cm) to ask for attention. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Behaviour", meta = (ClampMin = "0.0"))
	float ChaseRange = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Behaviour", meta = (ClampMin = "0.0"))
	float ChaseStopDistance = 130.f;

	/** Height (cm) of the little hops. Happy babies hop playfully, crying ones hop frantically. 0 disables. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Behaviour", meta = (ClampMin = "0.0"))
	float HopHeight = 20.f;

	/** Played now and then when the baby is content or happy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Baby|Life|Sound")
	TObjectPtr<USoundBase> BabbleSound;

private:
	float ReadNeed(EBabyStatType Stat) const;
	void RefreshMood();
	void UpdateCry(float DeltaTime);
	void UpdateMotion(float DeltaTime);
	bool CanMove() const;
	void RollIdentity();
	void DrawLabel() const;
	void UpdateBehaviour(float DeltaTime);
	bool MoveToward(const FVector& Target, float DeltaTime, float StopDistance);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	float StatPollTimer = 0.f;
	float Lowest = 100.f;
	float HappinessValue = 100.f;
	float CryTimer = 3.f;
	float GiggleTimer = 0.f;
	float WigglePhase = 0.f;
	float LastWiggleRoll = 0.f;

	enum class EIdleAction : uint8 { None, Wander, LookAround };
	EIdleAction Action = EIdleAction::None;
	float ActionTimer = 3.f;
	float ActionElapsed = 0.f;
	FVector HomeLocation = FVector::ZeroVector;
	bool bHasHome = false;
	FVector WanderTarget = FVector::ZeroVector;
	float LookYaw = 0.f;

	float HopTimer = 4.f;

	/** Time a physics-simulating (dropped) baby has been at rest; once settled we switch it to kinematic so it can move. */
	float SettleTimer = 0.f;
	float HopElapsed = -1.f;
	float HopDuration = 0.5f;
	float LastHopZ = 0.f;

	float BabbleTimer = 8.f;

	float HungerMult = 1.f, SleepMult = 1.f, HygieneMult = 1.f, CryMult = 1.f;
};
