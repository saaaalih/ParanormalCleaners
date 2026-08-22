// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayerHeadTypes.h"

const FHeadDefinition* UPlayerHeadDataAsset::FindHead(FName HeadId) const
{
	if (HeadId.IsNone())
	{
		return nullptr;
	}

	return Heads.FindByPredicate([HeadId](const FHeadDefinition& Head)
	{
		return Head.HeadId == HeadId;
	});
}

FName UPlayerHeadDataAsset::GetDefaultHeadId() const
{
	return Heads.Num() > 0 ? Heads[0].HeadId : NAME_None;
}

int32 UPlayerHeadDataAsset::IndexOfHead(FName HeadId) const
{
	const int32 Index = Heads.IndexOfByPredicate([HeadId](const FHeadDefinition& Head)
	{
		return Head.HeadId == HeadId;
	});

	return Index != INDEX_NONE ? Index : 0;
}
