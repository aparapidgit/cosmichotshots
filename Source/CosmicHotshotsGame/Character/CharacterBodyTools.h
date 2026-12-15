// Editor-script helpers for the characters' bodies (Scripts/create_spark_body_assets.py). Nothing in the game calls them.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CharacterBodyTools.generated.h"

class UBlendSpace;

UCLASS()
class COSMICHOTSHOTSGAME_API UCharacterBodyTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Works out a blend space's sample grid after a script has set its samples. The engine does this only in its
	 * own blend space editor; without it the blend space plays nothing. Returns the number of valid samples.
	 * Does nothing outside the editor.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cosmic Hotshots|Editor")
	static int32 ResampleBlendSpace(UBlendSpace* BlendSpace);
};
