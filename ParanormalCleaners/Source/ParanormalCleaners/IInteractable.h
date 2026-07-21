// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IInteractable.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

// Character'ın etkileşime girdiği her şeyin (Interactable eşyalar, ileride Environment objeleri:
// kapı, kol, ritüel eşyası vb.) ortak sözleşmesi. Yetki/RPC akışı burada YOK ve olmayacak;
// bu sadece AParanormalCharacter'ın çağıracağı fonksiyonları tip bağımsız hale getiren bir kontrat.
// Hasar (ApplyDamage/TakeDamage) akışı bilinçli olarak bu interface'in dışında tutulur.
class PARANORMALCLEANERS_API IInteractable
{
	GENERATED_BODY()

public:
	// Parametre adı bilinçli olarak "Instigator" değil: AActor'ın kendi yerleşik Instigator
	// üyesini gölgelememesi için (AActor-türevli sınıflarda C4458 hatasına yol açar).
	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	void OnInteract(AActor* InteractingActor);

	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	bool CanInteract() const;

	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	FText GetInteractionPrompt() const;
};
