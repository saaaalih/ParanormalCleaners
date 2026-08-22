// Fill out your copyright notice in the Description page of Project Settings.

#include "ParanormalGameInstance.h"
#include "PlayerHeadTypes.h"
#include "ParanormalSaveGame.h"
#include "Kismet/GameplayStatics.h"

void UParanormalGameInstance::Init()
{
	Super::Init();

	// Oyun açılırken tercih diskten okunur; menü ekranı açıldığında seçim zaten yerinde olur
	LoadCosmetics();
}

UPlayerHeadDataAsset* UParanormalGameInstance::GetHeadData()
{
	if (CachedHeadData)
	{
		return CachedHeadData;
	}

	if (!HeadDataAsset.IsNull())
	{
		CachedHeadData = HeadDataAsset.LoadSynchronous();
	}

	return CachedHeadData;
}

FName UParanormalGameInstance::GetSelectedHeadId()
{
	UPlayerHeadDataAsset* Data = GetHeadData();
	if (!Data)
	{
		// Liste hiç atanmamışsa elimizdeki ham seçimi döndürmekten başka yapacak şey yok
		return SelectedHeadId;
	}

	// Kayıtlı id listede DURUYOR MU: asset silinmiş/yeniden adlandırılmış olabilir.
	// Doğrulama yapılmazsa oyuncu kafasız doğar.
	if (Data->FindHead(SelectedHeadId))
	{
		return SelectedHeadId;
	}

	return Data->GetDefaultHeadId();
}

void UParanormalGameInstance::SetSelectedHeadId(FName NewHeadId, bool bSaveToDisk)
{
	if (SelectedHeadId == NewHeadId)
	{
		return;
	}

	SelectedHeadId = NewHeadId;

	if (bSaveToDisk)
	{
		SaveCosmetics();
	}
}

const FHeadDefinition* UParanormalGameInstance::GetSelectedHeadDefinition()
{
	UPlayerHeadDataAsset* Data = GetHeadData();
	if (!Data)
	{
		return nullptr;
	}

	return Data->FindHead(GetSelectedHeadId());
}

void UParanormalGameInstance::SaveCosmetics()
{
	UParanormalSaveGame* Save = Cast<UParanormalSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UParanormalSaveGame::StaticClass()));

	if (!Save)
	{
		return;
	}

	Save->SelectedHeadId = SelectedHeadId;
	UGameplayStatics::SaveGameToSlot(Save, UParanormalSaveGame::SlotName, UParanormalSaveGame::UserIndex);
}

void UParanormalGameInstance::LoadCosmetics()
{
	if (!UGameplayStatics::DoesSaveGameExist(UParanormalSaveGame::SlotName, UParanormalSaveGame::UserIndex))
	{
		// İlk çalıştırma: seçim boş kalır, GetSelectedHeadId varsayılana düşer
		return;
	}

	if (const UParanormalSaveGame* Save = Cast<UParanormalSaveGame>(
		UGameplayStatics::LoadGameFromSlot(UParanormalSaveGame::SlotName, UParanormalSaveGame::UserIndex)))
	{
		SelectedHeadId = Save->SelectedHeadId;
	}
}

UParanormalGameInstance* UParanormalGameInstance::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	return Cast<UParanormalGameInstance>(UGameplayStatics::GetGameInstance(WorldContextObject));
}
