// Fill out your copyright notice in the Description page of Project Settings.

#include "MainMenuGameMode.h"
#include "MainMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	// Menüde oynanacak bir karakter yok: pawn spawn edilmez. Görüntüyü sahnedeki
	// Camera Actor sağlar (Auto Player Activation = Player 0).
	DefaultPawnClass = nullptr;

	MenuWidgetClass = UMainMenuWidget::StaticClass();
	MenuWidget = nullptr;
}

void AMainMenuGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!MenuWidgetClass)
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}

	MenuWidget = CreateWidget<UMainMenuWidget>(PC, MenuWidgetClass);
	if (MenuWidget)
	{
		// Fare imleci / UI input modu widget'ın kendi NativeConstruct'ında kurulur
		MenuWidget->AddToViewport(0);
	}
}
