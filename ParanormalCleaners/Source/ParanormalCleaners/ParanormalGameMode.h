// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ParanormalGameMode.generated.h"

class UDamageLedgerComponent;

// Bölüm KURALLARI burada yaşar: kim ne zaman doğar, ölünce ne olur, görev ne zaman
// başarılı/başarısız sayılır. Sadece sunucuda var olur (client'a replicate edilmez);
// client'ların görmesi gereken her durum AParanormalGameState / AParanormalPlayerState
// üzerinden yayılır. Mevcut BP_FirstPersonGameMode bu sınıfa reparent edilmelidir.
UCLASS()
class PARANORMALCLEANERS_API AParanormalGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AParanormalGameMode();

	// --- COMPONENTS ---

	// Hasar defteri / fatura takipçisi: GameMode client'a replike edilmediği için defter
	// doğası gereği yalnızca sunucudadır. Ödül havuzu/ceza katsayıları BP GameMode'dan ayarlanır.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Billing", meta = (AllowPrivateAccess = "true"))
	UDamageLedgerComponent* DamageLedger;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Billing")
	UDamageLedgerComponent* GetDamageLedger() const { return DamageLedger; }

	// --- PROPERTIES ---

	// Ölümden yeniden doğmaya kadar geçen süre (saniye)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rules")
	float RespawnDelay;

	// Kapalıysa ölen oyuncu bölüm sonuna kadar geri dönmez (hardcore modlar / yüksek zorluk
	// haritaları için); tüm ekip ölünce bölüm Failed olur
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rules")
	bool bAllowRespawn;

	// AÇIKSA ölen oyuncu sahnede yeniden doğmaz, ANA MENÜYE döner (istenen akış:
	// menü -> oyna -> öl -> menü). bAllowRespawn'dan ÖNCELİKLİDİR — açıkken respawn
	// hiç çalışmaz. Ko-op'ta "ölen arkadaşını bekler" davranışını isteyen bunu kapatır.
	//
	// UYARI (çok oyunculu): client için menüye dönmek SUNUCUDAN KOPMAK demektir;
	// oyuncu oturuma geri dönmek isterse yeniden bağlanmalıdır. Tek kişilik/host
	// akışında böyle bir sorun yoktur.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rules")
	bool bReturnToMenuOnDeath;

	// Ölümde dönülecek ana menü haritası
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rules")
	FName MenuLevelName;

	// Ölüm ile menüye dönüş arasındaki bekleme (sn): oyuncu öldüğünü GÖRSÜN,
	// ekran anında menüye sıçramasın
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rules")
	float ReturnToMenuDelay;

	// --- FUNCTIONS ---

	// AParanormalCharacter::Die() sunucuda çağırır. Respawn zamanlayıcısını kurar ve
	// "tüm ekip öldü mü?" kontrolünü yapar.
	UFUNCTION(BlueprintCallable, Category = "Rules")
	virtual void HandlePlayerDeath(AController* DeadController);

protected:
	// RespawnDelay dolunca çağrılır; controller'ı PlayerStart'tan yeniden doğurur
	virtual void RespawnPlayer(AController* Controller);

	// Oyuncuyu ana menü haritasına gönderir (host/standalone: OpenLevel, client: ClientTravel)
	virtual void ReturnPlayerToMenu(AController* Controller);

	// Yaşayan (ölmemiş pawn'a sahip) en az bir oyuncu var mı?
	bool IsAnyPlayerAlive() const;
};
