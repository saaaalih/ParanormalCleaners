// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "BillingTypes.h"
#include "ParanormalGameState.generated.h"

class AParanormalCreature;
class AParanormalCharacter;
class UMissionManagerComponent;

// Bir yaratık def edildiğinde tetiklenir (görev ilerlemesi, sayaç, ses buna bağlanır).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCreatureBanishedSignature, AParanormalCreature*, Creature, AController*, Banisher);

// Bir oyuncu öldüğünde tetiklenir (başarısızlık kontrolü, UI, "arkadaşın öldü" bildirimi).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerDiedSignature, AParanormalCharacter*, Player);

// Bir yıkılabilir prop yok edildiğinde tetiklenir (yalnızca sunucu; hasar defteri buna bağlanır).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnPropDestroyedSignature, const FString&, PropName, int32, PenaltyCost, AController*, ResponsibleInstigator);

// Bir oyuncu başka bir oyuncuya hasar verdiğinde tetiklenir (yalnızca sunucu; hasar defteri buna bağlanır).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnFriendlyFireSignature, AParanormalCharacter*, Victim, AController*, InstigatorController, float, Damage);

// Bölümün (görevin) genel akış fazı. Vertical slice için bilinçli olarak minimal;
// harita zorluk grupları / çoklu görev desteği geldiğinde genişletilecek.
UENUM(BlueprintType)
enum class EMissionPhase : uint8
{
	// Oyuncular hazırlanıyor (minibüs/başlangıç alanı), görev henüz başlamadı
	Preparing,
	// Görev aktif: arındırma, eşya kurtarma, bilgi toplama
	InProgress,
	// Ana görev tamamlandı, oyuncular çıkışa/minibüse dönüyor
	Extraction,
	// Bölüm başarıyla bitti (puan ekranı gösterilebilir)
	Completed,
	// Bölüm başarısız (örn. tüm ekip öldü)
	Failed
};

// Faz her değiştiğinde tetiklenir. BP kancasından (OnMissionPhaseChanged) farkı: C++ sistemleri
// de bağlanabilir (hasar defteri "Completed/Failed olunca faturayı kes" için bunu dinler).
// Sunucuda SetMissionPhase içinde, client'larda OnRep içinde yayınlanır.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMissionPhaseChangedSignature, EMissionPhase, NewPhase, EMissionPhase, OldPhase);

// HERKESE ortak, replicate edilen bölüm durumu burada yaşar (görev fazı, hedef listesi, bölüm
// sonu faturası vb.). Oyuncuya ÖZEL veriler (coin, kişisel puan) buraya DEĞİL,
// AParanormalPlayerState'e konur. Faz geçişlerine KARAR VEREN taraf burası değildir;
// karar mantığı (kurallar) AParanormalGameMode'da yaşar, burası sadece durumu tutar ve yayar.
UCLASS()
class PARANORMALCLEANERS_API AParanormalGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AParanormalGameState();

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- COMPONENTS ---

	// Görev/hedef durum makinesi (hedef listesi, ritüel ilerlemesi). Herkese ortak olduğu ve
	// görev olayları zaten bu sınıfın olay kanalından aktığı için GameState üzerinde yaşar.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission", meta = (AllowPrivateAccess = "true"))
	UMissionManagerComponent* MissionManager;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mission")
	UMissionManagerComponent* GetMissionManager() const { return MissionManager; }

	// --- PROPERTIES ---

	// Mevcut görev fazı; değiştiğinde tüm client'larda OnRep_MissionPhase tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_MissionPhase, VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	EMissionPhase MissionPhase;

	// Bölüm sonu faturası: hasar defteri (UDamageLedgerComponent) FinalizeBill ile doldurur.
	// Tek struct olarak replike edilir ki client'a atomik ulaşsın (yarım fatura gösterilmesin).
	UPROPERTY(ReplicatedUsing = OnRep_FinalBill, VisibleAnywhere, BlueprintReadOnly, Category = "Billing")
	FMissionBill FinalBill;

	// --- FUNCTIONS ---

	// Fazı değiştirir; sadece sunucuda çalışır (GameMode/MissionManager çağırır). Aynı faza tekrar geçiş yok sayılır.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetMissionPhase(EMissionPhase NewPhase);

	// Faz değişince UI/müzik/ışık gibi tepkilerin C++'a dokunmadan Blueprint'te
	// yakalanabileceği kanca (hem sunucu hem client'ta tetiklenir)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mission Events")
	void OnMissionPhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase);

	// Nihai fatura kesilir (yalnızca sunucu; UDamageLedgerComponent çağırır) ve herkese yayılır
	void SetFinalBill(const FMissionBill& Bill);

	// Fatura hazır olduğunda UI'ın C++'a dokunmadan yakalayacağı kanca (hem sunucu hem client'ta);
	// veriye FinalBill property'sinden erişilir
	UFUNCTION(BlueprintImplementableEvent, Category = "Billing Events")
	void OnFinalBillReady();

	// --- GLOBAL OYUN OLAYLARI (görev/muhasebe sistemlerinin merkezi tüketim kanalı) ---
	// Bu delegate'ler SUNUCUDA tetiklenir; tüketiciler (MissionManager, DamageLedger) burayı
	// dinler. Client'a yansıması gereken durum (görev ilerlemesi, fatura vb.) ayrıca replike
	// edilen MissionPhase/Objectives/FinalBill benzeri alanlardan akar.

	UPROPERTY(BlueprintAssignable, Category = "Mission Events")
	FOnCreatureBanishedSignature OnCreatureBanished;

	UPROPERTY(BlueprintAssignable, Category = "Mission Events")
	FOnPlayerDiedSignature OnPlayerDied;

	UPROPERTY(BlueprintAssignable, Category = "Mission Events")
	FOnPropDestroyedSignature OnPropDestroyed;

	UPROPERTY(BlueprintAssignable, Category = "Mission Events")
	FOnFriendlyFireSignature OnFriendlyFire;

	// Hem sunucuda (SetMissionPhase) hem client'larda (OnRep) yayınlanır; C++ sistemleri ve
	// BP'ler faz geçişini buradan da dinleyebilir
	UPROPERTY(BlueprintAssignable, Category = "Mission Events")
	FOnMissionPhaseChangedSignature OnMissionPhaseChangedEvent;

	// Olay kaynakları tarafından çağrılır (yalnızca sunucuda geçerli). Delegate'i yayınlar;
	// olay kaynağını (creature/character/prop) merkezî kanala taşır — spagetti önlenir.
	void NotifyCreatureBanished(AParanormalCreature* Creature, AController* Banisher);
	void NotifyPlayerDied(AParanormalCharacter* Player);
	void NotifyPropDestroyed(const FString& PropName, int32 PenaltyCost, AController* ResponsibleInstigator);
	void NotifyFriendlyFire(AParanormalCharacter* Victim, AController* InstigatorController, float Damage);

protected:
	// MissionPhase replicate olduğunda client'ta OnMissionPhaseChanged'i tetikler
	UFUNCTION()
	void OnRep_MissionPhase(EMissionPhase OldPhase);

	// FinalBill replicate olduğunda client'ta OnFinalBillReady'yi tetikler
	UFUNCTION()
	void OnRep_FinalBill();
};
