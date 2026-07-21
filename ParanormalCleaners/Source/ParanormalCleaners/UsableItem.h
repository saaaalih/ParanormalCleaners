// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InteractableItem.h"
#include "UsableItem.generated.h"

UCLASS()
class PARANORMALCLEANERS_API AUsableItem : public AInteractableItem
{
	GENERATED_BODY()

public:
	AUsableItem();

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- PROPERTIES ---

	// Represents the toggle state (e.g., Flashlight On/Off, Radio On/Off)
	UPROPERTY(ReplicatedUsing = OnRep_IsActive, EditAnywhere, BlueprintReadWrite, Category = "Usable Properties")
	bool bIsActive;

	// --- FUNCTIONS ---

	// Toggles the active state of the item (Flashlight / Radio)
	UFUNCTION(BlueprintCallable, Category = "Usable Functions")
	virtual void ToggleUse();

	// AInteractableItem'daki genel Use() kancasını bu tipin kendi davranışına (ToggleUse) bağlar
	virtual void Use() override;

protected:
	// RepNotify function triggered when bIsActive changes on clients
	UFUNCTION()
	virtual void OnRep_IsActive();
};
