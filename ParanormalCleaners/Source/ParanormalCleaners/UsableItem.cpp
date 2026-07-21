// Fill out your copyright notice in the Description page of Project Settings.


#include "UsableItem.h"
#include "Net/UnrealNetwork.h"

AUsableItem::AUsableItem()
{
	// Default state is inactive
	bIsActive = false;
}

void AUsableItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUsableItem, bIsActive);
}

void AUsableItem::ToggleUse()
{
	// Toggle state on Server, which replicates to clients
	if (HasAuthority())
	{
		bIsActive = !bIsActive;
		
		// Manually call RepNotify on Server to ensure local consistency (as Server does not automatically fire RepNotifies)
		OnRep_IsActive();
	}
}

void AUsableItem::Use()
{
	ToggleUse();
}

void AUsableItem::OnRep_IsActive()
{
	// Client and Server response to bIsActive change (e.g. toggle mesh visibility, turn light on/off, play sound)
}
