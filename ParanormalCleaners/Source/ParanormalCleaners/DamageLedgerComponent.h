// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BillingTypes.h"
#include "ParanormalGameState.h"
#include "DamageLedgerComponent.generated.h"

class APlayerState;

// HASAR DEFTERİ VE FATURA TAKİPÇİSİ: Bölüm boyunca kırılan eşyaların ve dost ateşinin
// muhasebesini tutar; bölüm bitince (Completed/Failed) "Şirket Hasar Faturası"nı keser.
//
// AParanormalGameMode'un üzerinde default subobject olarak yaşar — GameMode client'lara hiç
// replike edilmediği için defter DOĞASI GEREĞİ sadece sunucudadır; ayrıca yetki kontrolü
// gerektirmez ama yine de emniyet kemeri olarak tutulur. Client'ların göreceği tek şey,
// FinalizeBill'in ürettiği ve GameState üzerinden replike edilen FMissionBill özetidir.
//
// Olayları DOĞRUDAN dinlemez; AParanormalGameState'in merkezi olay kanalına
// (OnPropDestroyed / OnFriendlyFire / OnMissionPhaseChangedEvent) abone olur — kaynaklar
// (prop, karakter) defterin varlığından habersizdir, spagetti oluşmaz.
UCLASS(ClassGroup = (Gameplay))
class PARANORMALCLEANERS_API UDamageLedgerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDamageLedgerComponent();

	// --- TUNING ---

	// Bölümün brüt ödül havuzu; cezalar bundan düşülür (harita zorluğuna göre BP'de ayarlanır)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Billing")
	int32 MissionRewardPool;

	// Dost ateşinde verilen 1 puan hasarın coin cezası karşılığı
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Billing")
	float FriendlyFireCoinPerDamage;

	// --- API ---

	// Faturayı kesip GameState'e yayınlar. Normalde faz Completed/Failed olunca otomatik çağrılır;
	// test için BP'den elle de tetiklenebilir. bGrantPayout: net ödeme oyunculara coin olarak
	// dağıtılsın mı (Completed'da evet, Failed'da hayır — batan görevden maaş çıkmaz).
	// İkinci çağrı yok sayılır (fatura bir kez kesilir).
	UFUNCTION(BlueprintCallable, Category = "Billing")
	void FinalizeBill(bool bGrantPayout);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Billing")
	int32 GetTotalPenalty() const;

protected:
	virtual void BeginPlay() override;

	// --- GAMESTATE OLAY KANALI ABONELİKLERİ (yalnızca sunucuda tetiklenirler) ---

	UFUNCTION()
	void HandlePropDestroyed(const FString& PropName, int32 PenaltyCost, AController* ResponsibleInstigator);

	UFUNCTION()
	void HandleFriendlyFire(AParanormalCharacter* Victim, AController* InstigatorController, float Damage);

	UFUNCTION()
	void HandleMissionPhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	// Controller'dan sorumlu PlayerState'i çözer (AI controller'larda null döner — "Bilinmeyen")
	APlayerState* ResolvePlayerState(AController* Controller) const;

	// Ham defter kayıtları (SADECE SUNUCU; replike edilmez)
	UPROPERTY()
	TArray<FDamageLedgerEntry> Entries;

	// Fatura kesildi mi? (Completed sonrası Failed gibi çift tetiklemelere karşı kilit)
	bool bFinalized;
};
