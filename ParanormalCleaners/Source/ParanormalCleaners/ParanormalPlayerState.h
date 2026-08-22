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

	// --- KİŞİSELLEŞTİRME (kafa seçimi) ---

	// Oyuncunun seçtiği kafanın id'si. Kozmetik olmasına rağmen burada ve REPLİKE
	// yaşar, çünkü kafayı sadece sahibi değil HERKES görmelidir. Pawn'da tutulsaydı
	// her ölümde kaybolurdu; PlayerState oyuncu bağlı kaldığı sürece ayakta kalır.
	UPROPERTY(ReplicatedUsing = OnRep_HeadId, BlueprintReadOnly, Category = "Cosmetics")
	FName HeadId;

	// Client kendi seçimini sunucuya bildirir. PlayerState'in Owner'ı oyuncunun
	// PlayerController'ıdır, bu yüzden Server RPC buradan güvenle çağrılabilir —
	// yalnızca bunun için ayrı bir PlayerController sınıfı açmaya gerek kalmaz.
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Cosmetics")
	void ServerSetHeadId(FName NewHeadId);

	// Seçimi sunucuda uygular (RPC ve sunucu-içi çağrılar buradan geçer).
	// Gelen id listede yoksa varsayılana düşer — bozuk/eski id kafasız oyuncu yaratmaz.
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void SetHeadId(FName NewHeadId);

	// Kafayı bu oyuncunun pawn'ına uygular. Hem OnRep'ten hem de pawn'ın kendisinden
	// çağrılır: hangisi önce gelirse gelsin sonuç aynıdır. (Bu projede bilinen tuzak:
	// client'ta BeginPlay, PlayerState/possession replikasyonundan ÖNCE gelebiliyor —
	// bkz. AParanormalCharacter::PawnClientRestart.)
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void ApplyHeadToPawn();

	// Kafa değişince UI/BP tarafının yakalayabileceği kanca
	UFUNCTION(BlueprintImplementableEvent, Category = "Cosmetics")
	void OnHeadChanged(FName NewHeadId);

protected:
	// Coins replicate olduğunda client'ta OnCoinsChanged'i tetikler
	UFUNCTION()
	void OnRep_Coins();

	// Kafa seçimi replicate olduğunda client'ta pawn'a uygular
	UFUNCTION()
	void OnRep_HeadId();
};
