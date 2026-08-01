// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "CreatureAIController.generated.h"

class AParanormalCreature;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;

// Yaratığın davranış durumu. Vertical slice için bilinçli olarak küçük bir FSM;
// davranış çeşitliliği arttığında (korkma, tuzak kurma, eşya fırlatma...) StateTree'ye
// taşınabilir — gövde (AParanormalCreature) hiçbir değişiklik gerektirmez.
UENUM(BlueprintType)
enum class ECreatureAIState : uint8
{
	// Rastgele noktalara sakin sakin yürüyor
	Wandering,
	// Bir oyuncuyu görüyor/hatırlıyor, ona koşuyor; menzile girince saldırıyor
	Chasing,
	// Bir GÜRÜLTÜ duydu: sesin geldiği KONUMA gidiyor (oyuncunun kendisine değil — wallhack yok).
	// Yolda oyuncuyu görürse Chasing'e terfi eder; konuma varıp kimseyi bulamazsa Wandering'e döner.
	Investigating,
	// Weakened + korkak profilli (bFleeWhenWeakened) yaratık oyunculardan kaçıyor; fırsat varsa
	// bir eşyaya saklanıyor. Davranış ağacının EN öncelikli dalı — savaşı da ezer (görülen
	// oyuncu hedeflenmez, vurulunca bile kaçmaya devam eder).
	Fleeing
};

// Yaratığın BEYNİ: algı (görüş) + durum makinesi + hareket emirleri burada yaşar.
// Gövdeye (AParanormalCreature) sadece "koş/saldır" der; canı, hasarı, ödülü gövde yönetir.
UCLASS()
class PARANORMALCLEANERS_API ACreatureAIController : public AAIController
{
	GENERATED_BODY()

public:
	ACreatureAIController();

	virtual void Tick(float DeltaTime) override;

	// --- TUNING ---

	// GÖRÜŞ algısı ayarları artık BP'den değiştirilebilir (constructor'da kurulur, BeginPlay'de
	// güncel değerlerle yeniden uygulanır). Böylece kör-ama-keskin-kulaklı yaratık (kütüphane:
	// düşük SightRadius, yüksek HearingRange) ile normal görüşlü yaratık (gemi) aynı C++ sınıfından
	// yalnızca BP değeriyle türetilir — AI arkadaşının lane'ine kapı açar.

	// Oyuncuyu FARK ETME yarıçapı (cm)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float SightRadius;

	// Görüşten ÇIKMA yarıçapı (cm); SightRadius'tan büyük olmalı — sınırda flip-flop olmasın
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float LoseSightRadius;

	// Çevresel görüş açısı (derece, tek yön; 75 = 150° toplam koni)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float PeripheralVisionAngle;

	// Dolaşırken her seferinde bu yarıçap içinde rastgele bir nokta seçilir
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Wander")
	float WanderRadius;

	// İki dolaşma hedefi arasında verilen mola aralığı (rastgele min-max)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Wander")
	float WanderPauseMin;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Wander")
	float WanderPauseMax;

	// Görüş kaybedildikten sonra hedefi unutmadan önce beklenen süre (sn) — oyuncu köşeyi
	// dönünce yaratık anında pes etmesin, bir süre peşinden gelsin
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float LoseInterestDelay;

	// İşitme menzili (cm). Gürültü motorundan gelen olaylarda Loudness bu menzili ÇARPAR:
	// Loudness 2.0'lık bir ses bu menzilin 2 katından duyulur (bkz. UParanormalNoiseEmitter)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float HearingRange;

	// Ses konumuna vardıktan sonra (veya yol bulunamazsa) araştırmanın iptal edileceği emniyet
	// süresi — yaratık ulaşılmaz bir ses noktasına sonsuza dek kilitlenmesin
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Perception")
	float InvestigateTimeout;

	// --- TAKTİK POSSESSION (pusu / saklanma) ---
	// P debug tuşunun kalıcı yerine geçen karar mantığı. Karar burada (AI lane), uygulama
	// UPossessableComponent'te (mimari lane) — sözleşme: FindNearestPossessable -> CanBePossessed
	// -> ServerStartPossession. Yalnızca sunucuda çalışır; hiçbir alanı replike edilmez.

	// AI possession taktiğini kullansın mı? Varsayılan KAPALI: mevcut sahneler/BP'ler etkilenmez,
	// possession'lı yaratık profilinde (BP) açılır. Kaçarken eşyaya saklanma da bu bayrağa tabidir.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Possession")
	bool bUsePossessionTactic;

	// Ele geçirilecek eşya aranırken taranacak yarıçap (cm). P debug tuşu testiyle aynı varsayılan (2000).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Possession")
	float PossessSearchRadius;

	// İki BAŞARILI possession arasındaki asgari süre (sn) — yaratık eşyadan eşyaya zıplayıp durmasın
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Possession")
	float PossessCooldown;

	// Pusu olasılığı [0..1]: ses duyup araştırmaya ÇIKARKEN ("duydu ama görmedi" anı) zar atılır;
	// tutarsa sese yürümek yerine yakın bir eşyaya girip bekler. Kaçış saklanmasında zar atılmaz.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Possession")
	float PossessChance;

	// --- KAÇIŞ (Weakened huyu — korkak profil) ---

	// Açıksa yaratık Weakened durumdayken oyunculardan kaçar (ritüel sonrası "avcı av oldu" hissi).
	// Varsayılan KAPALI: mevcut test sahnesi (Weakened + saldırgan) aynen çalışmaya devam eder.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Flee")
	bool bFleeWhenWeakened;

	// Kaçışı tetikleyen oyuncu yakınlığı (cm). Kaçış başladıktan sonra bunun 1.5 katına çıkana
	// kadar sürer (görüş Sight/LoseSight çiftindeki gibi sınırda flip-flop olmasın)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Flee")
	float FleeTriggerRange;

	// Her kaçış adımında nav noktası bu yarıçapta aranır; örnekler arasından tehdide EN UZAK seçilir
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Flee")
	float FleeDistance;

	// --- API (gövde çağırır) ---

	// Yaratık hasar aldığında gövdenin TakeDamage'i çağırır: saldıran görüş dışında olsa bile hedef olur
	void NotifyDamagedBy(APawn* Attacker);

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

	// Algı güncellemesi: oyuncu görüldü/kayboldu
	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	void SetTarget(APawn* NewTarget);
	void ClearTarget();

	// Duyulan sesin konumuna yürümeye başlar (Chasing bundan her zaman önceliklidir)
	void StartInvestigating(const FVector& NoiseLocation);

	void TickWandering();
	void TickChasing();
	void TickInvestigating();
	void TickFleeing();

	// Kaçış dalının koşulu: Weakened + korkak profil + tehdit menzilde (Fleeing'deyken histerezisli)
	bool ShouldFlee() const;

	// Kaçışa başla: hedef/ses hafızasını bırak, önce eşyaya saklanmayı dene, olmazsa uzağa koş
	void StartFleeing();

	// Pusu/saklanma: yakındaki bir eşyayı ele geçirmeyi DENER (cooldown + opsiyonel zar).
	// Başarılıysa FSM bir sonraki Tick'te IsPossessing kapısıyla kendiliğinden duraklar.
	// bIgnoreChance: kaçış saklanmasında zar atılmaz (çaresizlik), pusuda atılır.
	bool TryTacticalPossession(bool bIgnoreChance);

	// Possession bittiği İLK Tick'te çağrılır: bayat hedef/ses hafızasını temizler (yaratık uzakta
	// belirdiyse eski hedefe ışınlanmış gibi beeline atmasın)
	void HandlePossessionJustEnded();

	// Menzil sınırı olmadan en yakın YAŞAYAN oyuncu (kaçış tehdidi ölçümü); yoksa null
	class AParanormalCharacter* FindNearestLivingPlayer() const;

	// Hedef hâlâ geçerli mi (yaşıyor, bağlı, banish olmamış)?
	bool IsTargetValid() const;

	UPROPERTY()
	UAISenseConfig_Sight* SightConfig;

	UPROPERTY()
	UAISenseConfig_Hearing* HearingConfig;

	// Kontrol edilen gövde (OnPossess'te cache'lenir)
	UPROPERTY()
	AParanormalCreature* Creature;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	ECreatureAIState State;

	UPROPERTY()
	APawn* TargetPlayer;

	// Görüşün kaybedildiği an; LoseInterestDelay ile karşılaştırılır (0 = görüş sürüyor)
	float LostSightTime;

	// Bir sonraki dolaşma hedefinin seçileceği zaman
	float NextWanderTime;

	// Araştırmanın başladığı an; InvestigateTimeout ile karşılaştırılır
	float InvestigateStartTime;

	// --- HAFIZA ("blackboard" karşılığı — yalnız sunucu; ileride StateTree'ye birebir taşınır) ---

	// Duyulan son gürültünün konumu (Investigating dalı okur; TickInvestigating bitişte temizler)
	FVector LastNoiseLocation;
	bool bHasNoiseMemory;

	// Bir sonraki possession denemesine izin verilen zaman: başarıda PossessCooldown, boş/başarısız
	// denemede kısa retry beklenir (art arda gelen ayak sesleri zar spam'ine dönmesin)
	float NextPossessAllowedTime;

	// Possession'ın bittiği Tick'i yakalamak için (bkz. HandlePossessionJustEnded)
	bool bWasPossessingLastTick;
};
