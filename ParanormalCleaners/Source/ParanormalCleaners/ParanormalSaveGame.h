// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ParanormalSaveGame.generated.h"

// Oyuncunun MAKİNESİNDE kalan, bölümler ve oturumlar arası taşınan tercihleri.
// Şimdilik tek şey var: seçilen kafa. Mesh yolu değil ID saklanır — asset taşınsa
// veya yeniden adlandırılsa bile kayıt bozulmaz (bkz. FHeadDefinition::HeadId).
//
// Bu dosya OYUNCU tercihidir, oyun ilerlemesi değildir: coin/skor gibi veriler
// AParanormalPlayerState'te yaşar ve sunucu-yetkilidir.
UCLASS()
class PARANORMALCLEANERS_API UParanormalSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// Kişiselleştirme ekranından seçilen kafanın id'si
	UPROPERTY(BlueprintReadWrite, Category = "Cosmetics")
	FName SelectedHeadId;

	// Kayıt yuvasının adı — tek yerde tanımlı olsun ki yazan ve okuyan asla ayrışmasın
	static const FString SlotName;

	// Kullanıcı indeksi (tek kullanıcılı masaüstü oyunu: hep 0)
	static const int32 UserIndex;
};
