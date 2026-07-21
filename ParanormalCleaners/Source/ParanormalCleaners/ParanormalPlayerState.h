// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ParanormalPlayerState.generated.h"

// Oyuncuya özel, bölümler arası taşınacak veriler burada yaşar: coin ve deneyim puanı.
// Puan (Score) APlayerState'te zaten var (GetScore/SetScore), tekrar tanımlamıyoruz;
// sadece sunucu-yetkili artırma yardımcıları ekliyoruz. Takım/görev durumu gibi
// HERKESE ortak veriler buraya DEĞİL, AParanormalGameState'e konur.
UCLASS()
class PARANORMALCLEANERS_API AParanormalPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AParanormalPlayerState();

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- PROPERTIES ---

	// Mağazada harcanacak para birimi; değiştiğinde tüm client'larda OnRep_Coins tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_Coins, EditAnywhere, BlueprintReadOnly, Category = "Progression")
	int32 Coins;

	// --- FUNCTIONS ---

	// Coin ekler/çıkarır (negatif Delta = harcama). Sadece sunucuda çalışır; client çağrısı sessizce yok sayılır.
	// Harcamada yetersiz bakiye kontrolü çağıranın sorumluluğunda değildir: burada clamp'lenir, false döner.
	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool AddCoins(int32 Delta);

	// Görev puanı ekler (APlayerState::Score üzerine). Sadece sunucuda çalışır.
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddMissionScore(float Delta);

	// Coin değişince UI'ın C++'a dokunmadan yakalayabileceği kanca (hem sunucu hem client'ta tetiklenir)
	UFUNCTION(BlueprintImplementableEvent, Category = "Progression Events")
	void OnCoinsChanged(int32 NewCoins);

protected:
	// Coins replicate olduğunda client'ta OnCoinsChanged'i tetikler
	UFUNCTION()
	void OnRep_Coins();
};
