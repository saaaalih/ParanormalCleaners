// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BillingTypes.generated.h"

class APlayerState;

// Hasar defterine yazılan kaydın türü (bölüm sonu faturasında ayrı kalemler olarak listelenir)
UENUM(BlueprintType)
enum class EDamageLedgerEntryType : uint8
{
	// Yıkılabilir bir çevre objesi (ADestructibleProp) yok edildi
	PropDestroyed,
	// Bir oyuncu başka bir oyuncuya hasar verdi (dost ateşi)
	FriendlyFire
};

// SADECE SUNUCUDA yaşayan ham defter kaydı (UDamageLedgerComponent tutar, replike EDİLMEZ).
// Client'ların göreceği özet, bölüm sonunda FMissionBill olarak ayrıca üretilip replike edilir.
USTRUCT(BlueprintType)
struct FDamageLedgerEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	EDamageLedgerEntryType EntryType = EDamageLedgerEntryType::PropDestroyed;

	// İnsan-okur açıklama: kırılan eşyanın adı veya "X, Y'ye vurdu" özeti
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	FString Description;

	// Bu kalemin ödül havuzundan düşülecek coin cezası
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	int32 PenaltyCost = 0;

	// Sorumlu oyuncu (null = sorumsuz/yaratık kaynaklı; "Bilinmeyen" olarak faturalanır)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	APlayerState* ResponsiblePlayer = nullptr;

	// FriendlyFire kayıtlarında verilen ham hasar (fatura UI'ında "arkadaşına X hasar" satırı için)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	float Damage = 0.f;
};

// Bölüm sonu faturasında TEK OYUNCUNUN özet satırı ("Salih: -120 coin, 2 eşya, 35 dost ateşi")
USTRUCT(BlueprintType)
struct FPlayerBillEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	FString PlayerName;

	// Bu oyuncunun sebep olduğu toplam coin kesintisi
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	int32 TotalPenalty = 0;

	// Kırdığı eşya sayısı
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	int32 PropsBroken = 0;

	// Takım arkadaşlarına verdiği toplam hasar
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	float FriendlyFireDamage = 0.f;
};

// Bölüm sonunda GameState üzerinden HERKESE replike edilen nihai fatura. Tek struct olarak
// replike edilir ki kalemler/havuz/net ödeme client'a ATOMİK ulaşsın (parça parça gelip
// UI'ın yarım fatura göstermesi engellenır).
USTRUCT(BlueprintType)
struct FMissionBill
{
	GENERATED_BODY()

	// Oyuncu başına kesinti özeti (ceza sırasına göre sıralı gelir — en suçlu en üstte)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	TArray<FPlayerBillEntry> Entries;

	// Bölümün brüt ödül havuzu (cezalar düşülmeden önce)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	int32 RewardPool = 0;

	// Havuzdan tüm cezalar düşüldükten sonra kalan net ödeme (0'ın altına inmez)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	int32 NetPayout = 0;

	// Fatura kesildi mi? (OnRep tarafında "boş ilk değer" ile "gerçek fatura" ayrımı için)
	UPROPERTY(BlueprintReadOnly, Category = "Billing")
	bool bIsReady = false;
};
