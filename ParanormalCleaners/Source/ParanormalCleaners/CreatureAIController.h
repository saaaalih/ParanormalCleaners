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
	Investigating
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
};
