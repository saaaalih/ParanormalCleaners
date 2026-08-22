// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainMenuGameMode.generated.h"

class UMainMenuWidget;

// Ana menü haritasının kuralları: pawn YOK (menüde gezilecek karakter yok), sadece
// menü widget'ı ve sahnedeki manken (AHeadPreviewActor) vardır.
//
// KURULUM (ana menü haritasında):
//   World Settings > GameMode Override = bu sınıf (veya bundan türetilmiş BP)
//   Sahneye bir Camera Actor koy > Details > Auto Player Activation = Player 0
//   Sahneye bir AHeadPreviewActor koy, kameranın baktığı yere yerleştir
UCLASS()
class PARANORMALCLEANERS_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();

	virtual void BeginPlay() override;

	// Menü widget'ı. Varsayılan koddan kurulan UMainMenuWidget'tır; görünümü
	// değiştirmek isteyen ondan BP türetip buraya atar (WBP zorunlu DEĞİL).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Main Menu")
	TSubclassOf<UMainMenuWidget> MenuWidgetClass;

protected:
	UPROPERTY(Transient)
	UMainMenuWidget* MenuWidget;
};
