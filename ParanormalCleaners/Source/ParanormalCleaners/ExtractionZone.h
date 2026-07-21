// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExtractionZone.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AParanormalCharacter;

// VARIŞ / KAÇIŞ NOKTASI (kayık / minibüs): görev döngüsünü kapatan son halka. Sadece çıkış değil
// GİRİŞ de yönetir:
//   - GİRİŞ (Preparing): oyuncuları getirir; hepsi araçtan inince (bölgeden ayrılınca) görev
//     InProgress'e geçer — "gemiye çıktık, inip işe koyulun".
//   - ÇIKIŞ (Extraction): görev bitince tüm YAŞAYAN oyuncular bölgeye binince görev Completed olur
//     (şu anki L debug tuşunun kalıcı yerine geçer).
// Kayık/araç animasyonu ve scripted giriş-çıkış sahneleri BP kancalarından (OnAllPlayersAboard,
// OnMissionDeparture) oynatılır. TÜM mantık sunucu-yetkilidir; faz geçişleri GameState üzerinden replike olur.
UCLASS()
class PARANORMALCLEANERS_API AExtractionZone : public AActor
{
	GENERATED_BODY()

public:
	AExtractionZone();

protected:
	virtual void BeginPlay() override;

public:
	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* SceneRoot;

	// Araç/kayık görseli (opsiyonel; oyuncuyu engellemesin diye collision'sız — güverte/zemin ayrı yapılır)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* MeshComp;

	// "Araçta/gemide mi?" bu hacmin overlap'iyle bilinir; oyuncular BURAYA girip çıkar
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* TriggerVolume;

	// --- CONFIG ---

	// true ise Preparing fazında tüm yaşayan oyuncular bölgeden AYRILINCA görev InProgress'e geçer
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Extraction")
	bool bStartsMissionOnDisembark;

	// true ise Extraction fazında tüm yaşayan oyuncular bölgeye BİNİNCE görev Completed olur
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Extraction")
	bool bCompletesMissionOnBoard;

	// --- BLUEPRINT HOOKS (araç animasyonu / scripted sahne; TÜM makinelerde tetiklenir) ---

	// Bir oyuncu bölgeye bindi
	UFUNCTION(BlueprintImplementableEvent, Category = "Extraction|Events")
	void OnPlayerBoarded(AParanormalCharacter* Player);

	// Bir oyuncu bölgeden indi
	UFUNCTION(BlueprintImplementableEvent, Category = "Extraction|Events")
	void OnPlayerDisembarked(AParanormalCharacter* Player);

	// Tüm yaşayan oyuncular bindi, görev Completed'a geçiyor — varış/kalkış sahnesi, zafer animasyonu
	UFUNCTION(BlueprintImplementableEvent, Category = "Extraction|Events")
	void OnAllPlayersAboard();

	// Görev başladı: oyuncular araçtan indi, InProgress tetiklendi — araç uzaklaşma sahnesi
	UFUNCTION(BlueprintImplementableEvent, Category = "Extraction|Events")
	void OnMissionDeparture();

protected:
	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	// Binme/inme her değiştiğinde çağrılır (yalnızca sunucu): mevcut faza göre giriş/çıkış geçişini değerlendirir
	void EvaluatePhaseTransition();

	// Şu an YAŞAYAN tüm oyuncular bölgenin içinde mi? (en az bir yaşayan oyuncu şartı dahil)
	bool AreAllLivingPlayersInside() const;

	// En az bir oyuncu bir kez bölgeye girdi mi? (boş sahnede yanlış "hepsi indi" tetiklenmesini önler)
	bool bAnyoneEverBoarded;

	// Şu an bölgedeki oyuncular (yalnızca sunucuda anlamlı)
	UPROPERTY()
	TArray<AParanormalCharacter*> PlayersInside;

	// BP kancalarını tüm client'larda tetikler (araç sahneleri herkeste oynasın)
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBoardChanged(AParanormalCharacter* Player, bool bBoarded);

	// bAllAboard: true = OnAllPlayersAboard (çıkış), false = OnMissionDeparture (giriş)
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMissionMoment(bool bAllAboard);
};
