#include "Character/CharacterBodyTools.h"

#include "Animation/BlendSpace.h"

int32 UCharacterBodyTools::ResampleBlendSpace(UBlendSpace* BlendSpace)
{
	int32 NumValid = 0;
#if WITH_EDITOR
	if (BlendSpace)
	{
		BlendSpace->Modify();
		BlendSpace->ValidateSampleData();
		BlendSpace->ResampleData();
		for (const FBlendSample& Sample : BlendSpace->GetBlendSamples())
		{
			NumValid += Sample.bIsValid ? 1 : 0;
		}
	}
#endif
	return NumValid;
}
