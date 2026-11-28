#include "Game/CosmicHotshotsSettings.h"

#include "AI/AIDifficultyData.h"
#include "Character/CharacterDefinition.h"

UCosmicHotshotsSettings::UCosmicHotshotsSettings()
{
	// Defaults of the split-screen quality presets (Project Settings > Game > Cosmic Hotshots > Rendering).
	// One player: nothing changes. Two: no Lumen (global illumination and reflections are paid per viewport),
	// the player's own resolution and the cheaper anti-aliasing. Three and four: 90 % of that resolution and
	// plain shadow maps. (At 1080p the automatic resolution is about 73 %, so these are about 73 % and 66 %.)
	constexpr float TwoPlayerResolutionScale = 1.f;
	constexpr float ManyPlayerResolutionScale = 0.9f;
	const TCHAR* const NoLumenDiffuse = TEXT("r.Lumen.DiffuseIndirect.Allow 0");
	const TCHAR* const NoLumenReflections = TEXT("r.Lumen.Reflections.Allow 0");
	const TCHAR* const CheapAntiAliasing = TEXT("r.AntiAliasingMethod 2");
	const TCHAR* const NoVirtualShadowMaps = TEXT("r.Shadow.Virtual.Enable 0");

	QualityByPlayerCount.SetNum(MaxLocalPlayers);
	QualityByPlayerCount[1].ConsoleVariables = { NoLumenDiffuse, NoLumenReflections, CheapAntiAliasing };
	QualityByPlayerCount[1].ResolutionScale = TwoPlayerResolutionScale;
	QualityByPlayerCount[2].ConsoleVariables = { NoLumenDiffuse, NoLumenReflections, CheapAntiAliasing, NoVirtualShadowMaps };
	QualityByPlayerCount[2].ResolutionScale = ManyPlayerResolutionScale;
	QualityByPlayerCount[3] = QualityByPlayerCount[2];
}

TArray<const UCharacterDefinition*> UCosmicHotshotsSettings::GetRaceCharacters() const
{
	TArray<const UCharacterDefinition*> Result;
	for (const TSoftObjectPtr<UCharacterDefinition>& Entry : Characters)
	{
		const UCharacterDefinition* Character = Entry.LoadSynchronous();
		if (Character && Character->PassiveDefinition)
		{
			Result.Add(Character);
		}
	}
	return Result;
}

const UAIDifficultyData* UCosmicHotshotsSettings::GetAIDifficulty(int32 Index) const
{
	if (AIDifficulties.IsEmpty())
	{
		return GetDefault<UAIDifficultyData>();
	}
	const UAIDifficultyData* Difficulty = AIDifficulties[FMath::Clamp(Index, 0, AIDifficulties.Num() - 1)].LoadSynchronous();
	return Difficulty ? Difficulty : GetDefault<UAIDifficultyData>();
}

const UCharacterDefinition* UCosmicHotshotsSettings::FindCharacter(const FString& IndexOrName) const
{
	if (IndexOrName.IsNumeric())
	{
		const int32 Index = FCString::Atoi(*IndexOrName);
		return Characters.IsValidIndex(Index) ? Characters[Index].LoadSynchronous() : nullptr;
	}

	for (const TSoftObjectPtr<UCharacterDefinition>& Entry : Characters)
	{
		const FString AssetName = Entry.GetAssetName();

		// "DA_Character_TestHeavy" matches both the full name and "TestHeavy".
		FString ShortName = AssetName;
		int32 LastUnderscore = INDEX_NONE;
		if (AssetName.FindLastChar(TEXT('_'), LastUnderscore))
		{
			ShortName = AssetName.Mid(LastUnderscore + 1);
		}

		if (AssetName.Equals(IndexOrName, ESearchCase::IgnoreCase) || ShortName.Equals(IndexOrName, ESearchCase::IgnoreCase))
		{
			return Entry.LoadSynchronous();
		}
	}
	return nullptr;
}
