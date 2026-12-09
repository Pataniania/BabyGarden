// BabyGarden - Nursery system
#include "Nursery/NurseryDataAssets.h"

int32 UNurseryUpgradeDataAsset::GetCostForLevel(int32 CurrentLevel) const
{
	const double Cost = static_cast<double>(BaseCost) * FMath::Pow(static_cast<double>(CostMultiplier), static_cast<double>(FMath::Max(0, CurrentLevel)));
	return FMath::Clamp(FMath::RoundToInt(Cost), 0, MAX_int32 - 1);
}

float UNurseryUpgradeDataAsset::GetSpeedBonusForLevel(int32 Level) const
{
	return SpeedBonusPerLevel * static_cast<float>(FMath::Max(0, Level));
}

FName UNurseryUpgradeDataAsset::GetSaveKey() const
{
	return UpgradeId.IsNone() ? GetFName() : UpgradeId;
}
