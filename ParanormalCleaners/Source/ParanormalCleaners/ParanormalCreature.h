// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ParanormalCreature.generated.h"

class AController;

// YARATIK GÜÇ DURUMU SÖZLEŞMESİ: Ritüel sistemi, AI ve hasar sistemi arasındaki ortak dil.
// Ritüel (MissionManager) SET eder, AI OKUR ve huyunu değiştirir, hasar sistemi buna bakıp
// yaratığa zarar verip vermeyeceğine karar verir (bkz. AParanormalCreature::TakeDamage).
UENUM(BlueprintType)
enum class ECreatureState : uint8
{
	// Güçlü/ölümsüz: gelen TÜM hasar yok sayılır; tek çıkış yolu ritüeli tamamlamak
	Empowered,
	// Ritüel tamamlandı: zayıfladı, artık tekme-tokat dövülebilir (normal hasar akışı)
	Weakened,
	// Def edildi (HealthComp ölümüyle senkron); geri dönüşü olmayan son durum
	Banished
};

// Güç durumu her değiştiğinde tetiklenir (tüm makinelerde). AI controller huy değişimi için,
// UI "yaratık zayıfladı!" bildirimi için buna bağlanır.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCreatureStateChangedSignature, ECreatureState, NewState, ECreatureState, OldState);

// Perili mekandaki yaratığın GÖVDESİ: can, hasar alma, saldırı vuruşu, def olma (banish) ve
// bunların replikasyonu burada yaşar. KARAR verme (nereye yürü, kimi kovala) burada DEĞİL,
// ACreatureAIController'da yaşar — böylece aynı gövdeyle farklı huylarda yaratıklar (korkak,
// saldırgan, tuzakçı...) sadece controller/parametre değiştirerek türetilebilir.
// Def etme yöntemi genişlemesi (çevre elementi, büyüyle hapsetme) TakeDamage dışında ayrı
// giriş noktaları olarak eklenecek; bu sınıf o genişlemeye kapalı değil.
UCLASS()
class PARANORMALCLEANERS_API AParanormalCreature : public ACharacter
{
	GENERATED_BODY()

public:
	AParanormalCreature();

protected:
	virtual void BeginPlay() override;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Empowered'ken hasarı DAHA KAYNAĞINDA keser: OnTakeAnyDamage hiç tetiklenmez, HealthComp
	// dokunulmadan kalır (component tüm sahiplerde ortak; yaratığa özel kural yaratığın kendisinde).
	// Vuran yine de bedava kurtulmaz: yaratık saldırana yönelir + "işlemedi" FX'i oynar.
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// --- CREATURE STATE (güç durumu sözleşmesi) ---

	// Bu yaratığın doğduğu güç durumu. Vertical slice test sahnesi için varsayılan Weakened
	// (attack-only banish çalışmaya devam etsin); ritüelli haritalarda (Kütüphane) tasarımcı
	// instance/BP üzerinden Empowered seçer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|State")
	ECreatureState InitialCreatureState;

	// Mevcut güç durumu; değiştiğinde tüm client'larda OnRep_CreatureState tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_CreatureState, VisibleAnywhere, BlueprintReadOnly, Category = "Creature|State")
	ECreatureState CreatureState;

	// AI controller ve UI'ın dinlediği durum değişim kanalı (tüm makinelerde tetiklenir)
	UPROPERTY(BlueprintAssignable, Category = "Creature|Events")
	FOnCreatureStateChangedSignature OnCreatureStateChanged;

	// Durumu değiştirir; sadece sunucuda çalışır (ritüel/MissionManager çağırır).
	// Banished'ten geri dönüş yoktur; aynı duruma tekrar geçiş yok sayılır.
	UFUNCTION(BlueprintCallable, Category = "Creature|State")
	void SetCreatureState(ECreatureState NewState);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Creature|State")
	ECreatureState GetCreatureState() const { return CreatureState; }

	// --- HEALTH / BANISH ---

	// Can/hasar/def olma tespiti ortak component'te (oyuncuyla aynı sistem). "Def olma" =
	// HealthComp'un "ölüm"ü. MaxHealth'i ayarlamak için BP'de Components > HealthComp.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Creature|Health", meta = (AllowPrivateAccess = "true"))
	class UHealthComponent* HealthComp;

	// --- ANIMATION (prosedürel "süzülen hayalet" görsel katmanı) ---

	// Hover/lean/stun titremesi/saldırı lunge'ı/banish erimesi/possession geçişleri —
	// tamamı kozmetik, tamamı bu component'te (bkz. UGhostAnimationComponent). Idle
	// animasyonu atamak için: BP'de Components > GhostAnimComp > Idle Animation.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Creature|Animation", meta = (AllowPrivateAccess = "true"))
	class UGhostAnimationComponent* GhostAnimComp;

	// --- COMBAT ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Combat")
	float AttackDamage;

	// Bu mesafenin içindeyse saldırı vurabilir (AI controller da kovalarken bu değeri okur)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Combat")
	float AttackRange;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Combat")
	float AttackCooldown;

	// Wind-up süresi (sn): saldırı görseli başladıktan hasarın inmesine kadar geçen süre.
	// Oyuncuya kaçma penceresi verir; hasar timer'la gecikmeli uygulanır (bkz. PerformAttack).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Combat")
	float AttackWindupTime;

	// Vuruş ANINDAKİ menzil toleransı (AttackRange çarpanı). Wind-up sırasında geri kaçan
	// oyuncu ~150-200 cm açılabilir; 1.2'lik başlatma toleransı vuruşta kullanılsaydı
	// wind-up neredeyse hep boşa düşerdi. 1.6 = kararlı sprint kaçışı kurtarır, yerinde kalan yer.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Combat")
	float AttackImpactRangeMultiplier;

	// --- MOVEMENT ---

	// Sakin dolaşma hızı; kovalamaya geçince ChaseSpeed uygulanır (bkz. SetChasing)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Movement")
	float WanderSpeed;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Movement")
	float ChaseSpeed;

	// --- BANISH GÖRSELİ ---

	// true: eski davranış — def olunca ceset ragdoll'a düşer.
	// false (varsayılan): prosedürel "eriyip yok olma" (küçülme + girdap spin + zemine
	// batma, bkz. GhostAnimationComponent::StartBanishDissolve). Tek tıkla A/B karşılaştırılabilir.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Banish")
	bool bUseRagdollOnBanish;

	// --- REWARDS ---

	// Def eden oyuncunun PlayerState'ine yazılır (bkz. Banish)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Rewards")
	int32 BanishCoinReward;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Rewards")
	float BanishScoreReward;

	// --- FUNCTIONS ---

	// Hedefe saldırmayı DENER: cooldown'daysa veya menzil dışındaysa false döner.
	// AI controller karar verir, bu fonksiyon uygular — tersi asla olmaz.
	UFUNCTION(BlueprintCallable, Category = "Creature|Combat")
	bool PerformAttack(AActor* Target);

	// AI controller kovalamaya başlarken/bırakırken çağırır; tek iş hız profilini değiştirmek
	UFUNCTION(BlueprintCallable, Category = "Creature|Movement")
	void SetChasing(bool bChasing);

	// "Def olma" = HealthComp'un ölüm durumu; eski çağrı yerleri (AI controller) değişmeden çalışır
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Creature|Health")
	bool IsBanished() const;

	// Yaratığı doğrudan def eder — Empowered dokunulmazlığını (TakeDamage) ATLAYARAK. Scripted
	// top vuruşu, ileride büyüyle hapsetme gibi hasar-DIŞI def girişleri için. Ödül ve GameState
	// bildirimi normal banish'le AYNI yoldan akar (HealthComp->Kill -> OnDeath -> HandleBanish).
	// Banisher: def edenin controller'ı (ödül ona yazılır; scripted senaryoda null olabilir).
	UFUNCTION(BlueprintCallable, Category = "Creature|Health")
	void ForceBanish(AController* Banisher);

	// --- STUN (güç durumundan BAĞIMSIZ eksen) ---

	// Stunluyken AI FSM'i duraklar (controller okur). ECreatureState'ten AYRI tutulur bilinçli:
	// tuzak/tuz çemberi Empowered yaratığı da dondurabilmeli. Değişince client'larda OnRep tetiklenir.
	UPROPERTY(ReplicatedUsing = OnRep_IsStunned, VisibleAnywhere, BlueprintReadOnly, Category = "Creature|Stun")
	bool bIsStunned;

	// Süreli stun uygular (sadece sunucu). Duration <= 0 = SÜRESIZ (RitualBindZone zincirlemesi):
	// yalnızca EndStun veya def edilme çözer. Zaten stunluysa süre UZATILIR (max alınır), kısaltılmaz.
	UFUNCTION(BlueprintCallable, Category = "Creature|Stun")
	void ApplyStun(float Duration);

	// Stun'ı elle bitirir (sadece sunucu; süre dolması ve RitualBindZone serbest bırakma çağırır)
	UFUNCTION(BlueprintCallable, Category = "Creature|Stun")
	void EndStun();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Creature|Stun")
	bool IsStunned() const { return bIsStunned; }

	// --- POSSESSION (eşya ele geçirme; UPossessableComponent ile eşleşen yaratık tarafı) ---

	// Yaratık şu an bir eşyanın İÇİNDE mi (gövdesi gizli, AI duraklamış). Replike; AI controller okur.
	UPROPERTY(ReplicatedUsing = OnRep_IsPossessing, VisibleAnywhere, BlueprintReadOnly, Category = "Creature|Possession")
	bool bIsPossessing;

	// Bir eşyayı ele geçir (sunucu; UPossessableComponent::ServerStartPossession çağırır): gövdeyi
	// gizle, collision/hareketi kapat, AI'ı duraklat — "bir anda yaratık kayboldu". VesselLocation
	// bilgi amaçlı (gövde olduğu yerde gizli kalır; çıkışta buraya/uzağa ışınlanır).
	UFUNCTION(BlueprintCallable, Category = "Creature|Possession")
	void EnterPossession(const FVector& VesselLocation);

	// Ele geçirmeden çık (sunucu; UPossessableComponent bitişte çağırır): gövdeyi geri getir.
	// bEscape=true (kap yok edildi): oyunculardan uzak bir nav noktasında belirir (kaçış).
	// bEscape=false (normal/süre bitişi): eşyanın konumunda (VesselLocation) belirir.
	UFUNCTION(BlueprintCallable, Category = "Creature|Possession")
	void ExitPossession(const FVector& VesselLocation, bool bEscape);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Creature|Possession")
	bool IsPossessing() const { return bIsPossessing; }

	// --- BLUEPRINT HOOKS (VFX/ses/animasyon; tasarımcı C++'a dokunmadan implement eder) ---

	// Can her değiştiğinde (tüm makinelerde) tetiklenir
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnCreatureHealthChanged(float NewHealth, float MaxHealthValue);

	// Def olma anında (tüm makinelerde) tetiklenir — dissolve/duman efekti buraya bağlanacak
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnBanished();

	// Saldırı VURUŞU anında (tüm makinelerde) tetiklenir — hasar da bu anda iner.
	// (Wind-up sistemiyle birlikte artık saldırı BAŞLANGICINDAN AttackWindupTime sonra gelir.)
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnAttackPerformed(AActor* Target);

	// Saldırı HAZIRLANIRKEN (wind-up başlangıcı, tüm makinelerde) tetiklenir — gerilme
	// sesi/parlama buraya; hasar henüz İNMEDİ, oyuncunun kaçma penceresi bu an açılır
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnAttackWindup(AActor* Target);

	// Güç durumu değiştiğinde (tüm makinelerde) tetiklenir — zayıflama VFX'i (aura sönmesi,
	// renk değişimi) buraya bağlanacak
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnCreatureStateVisuals(ECreatureState NewState, ECreatureState OldState);

	// Empowered'ken vurulduğunda (tüm makinelerde) tetiklenir — "işlemedi" çınlaması/kıvılcım.
	// Oyuncuya "bu yoldan olmaz, ritüeli bul" dedirten en önemli görsel geri bildirim.
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnDamageIgnored(AActor* DamageCauser);

	// Stun başladığında (tüm makinelerde) tetiklenir — donma efekti, sersemleme animasyonu, yıldızlar
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnStunned();

	// Stun bittiğinde (tüm makinelerde) tetiklenir — silkinme, normale dönüş
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnStunEnded();

	// Bir eşyaya girerken (tüm makinelerde) tetiklenir — yaratık eşyaya "emiliyor" efekti/dumanı
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnEnterPossession();

	// Eşyadan çıkarken (tüm makinelerde) tetiklenir — yaratık yeniden maddeleşme efekti
	UFUNCTION(BlueprintImplementableEvent, Category = "Creature|Events")
	void OnExitPossession();

protected:
	// HealthComp->OnHealthChanged'e bağlanır; BP kancasını (OnCreatureHealthChanged) besler
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue);

	// HealthComp->OnDamaged'e bağlanır (sunucu): görüş dışından vurulsa bile saldırana yönelmek için
	UFUNCTION()
	void HandleDamaged(UHealthComponent* HC, float Damage, AController* InstigatedBy, AActor* DamageCauser);

	// HealthComp->OnDeath'e bağlanır. TÜM makinelerde def görsellerini uygular; SUNUCUDA ayrıca
	// ödül verir, AI'ı ayırır, GameState'e bildirir.
	UFUNCTION()
	virtual void HandleBanish(UHealthComponent* HC, AController* BanisherController);

	// Def olmanın GÖRSEL kısmı (ragdoll/collision); her makinede aynı ceset için ayrı tutulur
	void ApplyBanishVisuals();

	// Saldırı görsel kancasını tüm client'larda tetikler (animasyon herkes tarafından görülsün)
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAttackFX(AActor* Target);

	// Wind-up görsel kancasını tüm client'larda tetikler (geri çekilme + BP OnAttackWindup).
	// Unreliable: kaybolursa yalnızca görsel kaçar, hasar zamanlaması sunucuda güvende.
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAttackWindupFX(AActor* Target);

	// Wind-up timer'ının hedefi (yalnızca sunucu): iptal koşullarını ve VURUŞ menzilini
	// yeniden doğrulayıp hasarı uygular — hedef kaçtıysa hasar İNMEZ
	void DeliverAttackDamage();

	// Bekleyen wind-up saldırısını iptal eder (stun/banish/possession kesmeleri çağırır)
	void CancelPendingAttack();

	// "Hasar işlemedi" görsel kancasını tüm client'larda tetikler
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDamageIgnoredFX(AActor* DamageCauser);

	// CreatureState replicate olduğunda client'ta delegate + BP kancasını tetikler
	UFUNCTION()
	void OnRep_CreatureState(ECreatureState OldState);

	// bIsStunned replicate olduğunda client'ta stun BP kancalarını tetikler
	UFUNCTION()
	void OnRep_IsStunned();

	// bIsPossessing replicate olduğunda client'ta gizlenme görsellerini + BP kancasını uygular
	UFUNCTION()
	void OnRep_IsPossessing();

	// Gövdeyi gizle/geri getir (mesh görünürlük + capsule collision + hareket); tüm makinelerde aynı
	void ApplyPossessionVisuals(bool bHide);

	float LastAttackTime;

	// Süreli stun'ın bitiş zamanlayıcısı (süresiz stun'da kurulmaz)
	FTimerHandle StunTimerHandle;

	// --- WIND-UP SALDIRI DURUMU (yalnızca sunucuda anlamlı, replike DEĞİL) ---

	// Hasarın gecikmeli inişini süren timer
	FTimerHandle AttackWindupTimerHandle;

	// Vuruş anında doğrulanacak hedef (bu arada ölür/silinirse weak ptr güvenle boşalır)
	TWeakObjectPtr<AActor> PendingAttackTarget;

	// AttackCooldown < AttackWindupTime gibi uç ayarlara karşı ek kilit: wind-up
	// sürerken ikinci saldırı BAŞLATILAMAZ (cooldown tek başına bunu garanti etmez)
	bool bAttackWindupActive;
};
