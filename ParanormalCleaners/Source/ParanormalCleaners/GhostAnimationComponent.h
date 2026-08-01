// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GhostAnimationComponent.generated.h"

class AParanormalCreature;
class USkeletalMeshComponent;
class UAnimSequence;
class UGhostAnimInstance;

// "Süzülen hayalet" görsel katmanı: yaratığın mesh'ini prosedürel olarak sürer —
// kalıcı yükselme + sinüs bobbing (hover), harekete öne yatma / dönüşe yan yatma (lean),
// stun titremesi, saldırı geri çekilme/atılma (lunge), banish'te eriyip yok olma ve
// possession giriş/çıkış küçülme-büyüme geçişleri.
//
// TAMAMEN KOZMETİKTİR: hiçbir oynanış kararı vermez, hiçbir şey replike etmez. Kapsül
// yerde kalır (nav/collision/menzil değişmez), yalnızca mesh'in RELATIVE transform'u
// oynar. Tetikleyiciler gövdenin mevcut replike kancalarından gelir (OnRep'ler,
// multicast FX'ler) — yeni replike alan SIFIR. Dedicated server'da kendini kapatır.
//
// ABP gerekmez: IdleAnimation atanırsa single-node loop olarak oynatılır (iskelet pozu),
// prosedürel katman mesh COMPONENT transform'unu sürer — iki katman bağımsızdır.
UCLASS(ClassGroup = (Cosmetic), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UGhostAnimationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGhostAnimationComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- IDLE ---

	// Hayalet iskeletine ait, loop'lanacak idle animasyonu (ör. hayalet_UE5_yenilenmis_Anim).
	// Atanmazsa sistem salt prosedürel çalışır — hata/log yok, sadece iskelet sabit pozda kalır.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Idle")
	UAnimSequence* IdleAnimation;

	// --- HOVER (süzülme) ---

	// Mesh'in tabandan kalıcı yükselmesi (cm). Kapsül YERDE kalır — nav/menzil/çarpışma
	// değişmez, hayalet görsel olarak süzülür
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Hover")
	float FloatHeight;

	// Sinüs bobbing genliği (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Hover")
	float HoverAmplitude;

	// Bobbing frekansı (Hz), sakin/dolaşma hali
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Hover")
	float HoverFrequency;

	// Tam hızda (chase) frekans çarpanı — kovalarken "telaşlı çırpınma" hissi.
	// Hız oranı replikasyonsuz türetilir: Velocity zaten her makinede var (bkz. GetSpeedRatio)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Hover")
	float ChaseFrequencyMultiplier;

	// --- LEAN (yatış) ---

	// Tam hızda öne yatma açısı (derece)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Lean")
	float LeanForwardAngle;

	// Dönerken yana yatma açısı tavanı (derece); aktörün yaw değişim hızından türetilir
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Lean")
	float TurnRollAngle;

	// Yatış açılarının yumuşatma hızı (FInterpTo)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Lean")
	float LeanInterpSpeed;

	// --- STUN ---

	// Stun titremesi genliği (cm; X-Y düzleminde, farklı fazlı sin/cos)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Stun")
	float StunJitterAmplitude;

	// Stun titremesi frekansı (Hz)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Stun")
	float StunJitterFrequency;

	// --- ATTACK (lunge) ---

	// Wind-up sırasında geriye çekilme mesafesi (cm; "yay geriliyor" hissi)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float AttackLungeBackDistance;

	// Vuruş anında öne atılma mesafesi (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float AttackLungeForwardDistance;

	// Atılma sonrası tabana yumuşak dönüş süresi (sn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float AttackLungeRecoverTime;

	// --- ATTACK: KOL/PENÇE kemik animasyonu (UGhostAnimInstance üzerinden) ---

	// Wind-up'ta kolun kalkma açısı (derece, component-space). Rig'de yön ters görünürse
	// işareti çevir ya da ArmSwingAxis'i değiştir — C++ gerekmez
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float ArmRaiseAngle;

	// Vuruş anında kolun savrulma açısı (derece; kalkışın TERS yönü — aşağı/öne pençe)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float ArmStrikeAngle;

	// Wind-up'ta parmakların AÇILMA miktarı (derece; pençe geriliyor hissi)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float FingerSplayAngle;

	// Vuruşta parmakların KAPANMA miktarı (derece; pençe kavraması)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float FingerClawAngle;

	// Vuruş sinyali gelmezse (saldırı sunucuda iptal oldu: hedef kaçtı, stun...) kolun
	// kalkık bekleyeceği tolerans süresi (sn) — sonra Whiff'e geçer ("boşa salladı")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float WindupHoldGraceTime;

	// Boşa sallama (whiff) sonrası kolun/gövdenin yumuşakça tabana dönüş süresi (sn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	float AttackWhiffRecoverTime;

	// Savrulacak kol kemikleri (vars. sağ kol — Hayalet_Kol_Sag; sol eklenirse çift kol)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	TArray<FName> AttackArmBones;

	// Pençe parmak kemikleri (ebeveyn + boğumlar; rig'de olmayan adlar sessizce atlanır)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	TArray<FName> AttackFingerBones;

	// Kol savurmasının kemik-LOCAL ekseni (parmak kıvrımıyla aynı uzay). Local dönüş kemiği
	// eklemden koparamaz; yön beğenilmezse burada eksen (X/Y/Z) ya da açı işareti değiştirilir
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Attack")
	FVector ArmSwingAxis;

	// --- BANISH (eriyip yok olma) ---

	// Küçülüp yok olma süresi (sn); SetLifeSpan(8) aktör temizliği olarak ayrıca kalır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Banish")
	float BanishDuration;

	// Yok olurken hızlanan yaw dönüşünün tavanı (derece/sn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Banish")
	float BanishSpinRate;

	// Küçülürken zemine batma derinliği (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Banish")
	float BanishSinkDepth;

	// --- POSSESSION ---

	// Eşyaya girerken küçülme / çıkarken büyüme geçiş süresi (sn). Oynanış (collision,
	// hareket) ANINDA kapanır/açılır — bu süre yalnızca görsel geçiştir.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ghost|Possession")
	float PossessTransitionTime;

	// --- API (gövdenin tüm-makine kancalarından çağrılır) ---

	// Görsel katman bu makinede aktif mi (dedicated server'da false — çağıran anında
	// gizleme gibi görselsiz yola düşer)
	bool IsVisualActive() const { return bVisualActive; }

	// Wind-up başladı: mesh verilen süre boyunca geriye gerilir (MulticastAttackWindupFX)
	void NotifyAttackWindup(float WindupTime);

	// Vuruş anı: mesh öne fırlar, AttackLungeRecoverTime'da tabana döner (MulticastAttackFX)
	void NotifyAttackImpact();

	// Possession girişi: küçülerek kaybol; bitişte aktör gizlenir (ApplyPossessionVisuals)
	void StartPossessionVanish();

	// Possession çıkışı: küçükten büyüyerek belir (aktör çağırandan önce görünür yapılır)
	void StartPossessionAppear();

	// Banish: küçülme + hızlanan spin + zemine batma; bitişte aktör gizlenir (ApplyBanishVisuals)
	void StartBanishDissolve();

protected:
	// Ayrıcalıklı geçişler: locomotion/stun katmanını tamamen ezen durum makinesi
	enum class EGhostTransition : uint8
	{
		None,
		PossessVanish,
		PossessAppear,
		BanishDissolve,
		Hidden            // vanish/dissolve bitti; mesh gizli, tick boşta bekler
	};

	// Saldırı overlay fazları (geçişleri ezmez): Windup = gerilme, WindupHold = vuruş
	// sinyalini bekleme (grace), Recover = vuruş sonrası dönüş, Whiff = sinyal gelmedi,
	// boşa sallayıp tabana dön. Whiff olmasaydı iptal edilen saldırıda kol kalkık DONARDI.
	enum class ELungePhase : uint8 { None, Windup, WindupHold, Recover, Whiff };

	void TickLocomotion(float DeltaTime);
	void TickStunJitter(float DeltaTime);
	void TickPossessTransition(float DeltaTime);
	void TickBanishDissolve(float DeltaTime);

	// Hız oranı 0..1: |Velocity2D| / ChaseSpeed. Velocity her makinede replike —
	// AI durumunu (Chasing/Wandering) replike etmeden görsel fark buradan türetilir.
	float GetSpeedRatio() const;

	// Mesh relative transform'unu taban + verilen offset/rotasyon/scale ile uygular.
	// TÜM scale'ler BaseRelativeScale çarpımı, TÜM konumlar BaseRelativeLocation toplamıdır —
	// tasarımcının BP'de verdiği boyut/hiza asla ezilmez ("boyut SADECE mesh scale" kuralı).
	void ApplyMeshTransform(const FVector& LocalOffset, const FRotator& LocalDeltaRot, float ScaleFactor);

	// --- CACHE / DURUM ---

	UPROPERTY(Transient)
	AParanormalCreature* OwnerCreature = nullptr;

	UPROPERTY(Transient)
	USkeletalMeshComponent* MeshComp = nullptr;

	// Tasarımcının BP'de kurduğu taban transform (BeginPlay'de cache'lenir)
	FVector BaseRelativeLocation;
	FQuat BaseRelativeRotation;
	FVector BaseRelativeScale;

	bool bVisualActive = false;

	EGhostTransition Transition = EGhostTransition::None;
	float TransitionElapsed = 0.f;
	float BanishYaw = 0.f;

	// Hover fazı birikimli tutulur: frekans (hıza göre) değişse de bobbing sıçramaz
	float HoverPhase = 0.f;

	// Yumuşatılmış yatış açıları + roll türetimi için önceki kare yaw'ı
	float CurrentLeanPitch = 0.f;
	float CurrentLeanRoll = 0.f;
	float PrevOwnerYaw = 0.f;

	// Saldırı lunge overlay durumu
	ELungePhase LungePhase = ELungePhase::None;
	float LungeElapsed = 0.f;
	float LungeWindupTime = 0.35f;
	float CurrentLungeOffset = 0.f;

	// Kol/pençe kemik animasyonunun anlık açıları (component hesaplar, anim instance uygular)
	float CurrentArmSwing = 0.f;
	float CurrentFingerCurl = 0.f;

	// Mesh'e koddan atanan animasyon beyni (tasarımcı BP'de KENDİ ABP'sini atadıysa
	// null kalır — o durumda idle eski PlayAnimation yoluyla, kol animasyonu devre dışı)
	UPROPERTY(Transient)
	UGhostAnimInstance* GhostAnimInstance = nullptr;

	// Anlık açıları + statik konfigi anim instance'a yazar (her görsel tick sonunda)
	void PushBoneAnimInputs();
};
