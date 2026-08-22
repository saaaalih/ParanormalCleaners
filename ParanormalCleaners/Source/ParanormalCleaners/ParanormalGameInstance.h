// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "ParanormalGameInstance.generated.h"

class UPlayerHeadDataAsset;
struct FHeadDefinition;

// Harita değişimlerini AŞAN tek nesne. Kişiselleştirme ekranı ana menü haritasında,
// karakter ise oyun haritasında yaşadığı için seçimin ikisi arasında taşınması gerekir:
// GameInstance level travel'da yok edilmez, o yüzden seçim burada tutulur.
//
// Akış: menüde seç -> GameInstance'a yaz (+ diske kaydet) -> oyun haritası açılınca
// karakter/PlayerController buradan okuyup sunucuya bildirir -> PlayerState replike eder.
//
// KURULUM: Project Settings > Project > Maps & Modes > Game Instance Class = bu sınıf
// (veya bundan türetilen BP). Kafa listesi HeadDataAsset alanına atanır.
UCLASS(Config = Game)
class PARANORMALCLEANERS_API UParanormalGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	// Kafa seçeneklerinin tek kaynağı. BP alt sınıfından atanabilir; BP yapmak
	// istemeyen DefaultGame.ini'ye [/Script/ParanormalCleaners.ParanormalGameInstance]
	// HeadDataAsset=... satırını yazabilir.
	UPROPERTY(Config, EditDefaultsOnly, BlueprintReadOnly, Category = "Cosmetics")
	TSoftObjectPtr<UPlayerHeadDataAsset> HeadDataAsset;

	// Kafa listesini (gerekiyorsa yükleyerek) döndürür; atanmamışsa nullptr
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	UPlayerHeadDataAsset* GetHeadData();

	// Şu an seçili kafanın id'si. Kayıt yoksa veya kayıtlı id listede yoksa
	// listedeki ilk kafaya düşer — oyuncu asla kafasız kalmaz.
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Cosmetics")
	FName GetSelectedHeadId();

	// Seçimi değiştirir ve (bSaveToDisk ise) diske yazar
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void SetSelectedHeadId(FName NewHeadId, bool bSaveToDisk = true);

	// Seçili kafanın tarifi (bulunamazsa nullptr)
	const FHeadDefinition* GetSelectedHeadDefinition();

	// Diske yaz / diskten oku (Init içinde bir kez okunur)
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void SaveCosmetics();

	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void LoadCosmetics();

	// Herhangi bir yerden (widget, karakter, önizleme aktörü) kısa yoldan erişim
	static UParanormalGameInstance* Get(const UObject* WorldContextObject);

protected:
	// Oyuncunun seçimi. NAME_None ise henüz seçim yapılmamıştır (varsayılana düşülür).
	UPROPERTY(Transient)
	FName SelectedHeadId;

	// Yüklenmiş kafa listesi önbelleği (her erişimde LoadSynchronous çağırmamak için)
	UPROPERTY(Transient)
	UPlayerHeadDataAsset* CachedHeadData = nullptr;
};
