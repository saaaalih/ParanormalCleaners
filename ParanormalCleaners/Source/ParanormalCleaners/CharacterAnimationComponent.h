// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CharacterAnimationComponent.generated.h"

class ACharacter;
class USkeletalMeshComponent;
class UCharacterAnimInstance;
class UAnimSequence;

// Oyuncu gövdesinin PROSEDÜREL yürüyüşü. Karakter rig'i 8 kemik ve uzuvlar tek kemik
// olduğu için Mannequin animasyonlarını retarget etmek robotik durur; hareket koddan
// üretilir — aynı gerekçe ve aynı desen: bkz. UGhostAnimationComponent.
//
// İki katman sürer:
//   1) KEMİK — bacak/kol salınımı ve gövde burulması (UCharacterAnimInstance'a yazılır)
//   2) MESH COMPONENT — adım zıplaması (bob) ve hıza göre öne yatma (lean)
//
// TAMAMEN KOZMETİKTİR: replike edilen alan SIFIR, hız/kapsül/collision'a dokunmaz.
// Girdi olarak yalnızca Velocity okunur — o zaten replike olduğu için uzaktaki
// oyuncular da doğru yürür. Dedicated server'da kendini kapatır.
UCLASS(ClassGroup = (Cosmetic), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UCharacterAnimationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCharacterAnimationComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- KEMİK ADLARI (Blender rig'i: Kok / Govde / Gogus / KafaSoketi / Kol_L,R / Bacak_L,R) ---
	// Rig değişirse C++'a dokunmadan buradan güncellenir; olmayan ad sessizce atlanır.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FName LeftLegBone = TEXT("Bacak_L");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FName RightLegBone = TEXT("Bacak_R");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FName LeftArmBone = TEXT("Kol_L");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FName RightArmBone = TEXT("Kol_R");

	// Adımla hafifçe burulan gövde kemiği (boş bırakılırsa burulma olmaz)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FName TorsoBone = TEXT("Govde");

	// --- SALINIM EKSENLERİ (kemik-LOCAL) ---
	// DİKKAT: bu rig'de kemiğin KENDİ BOY EKSENİ yerel Y'dir (Blender'ın "kemik +Y boyunca
	// dizilir" kuralı, bkz. YURUYUS_ANIMASYONU_NOTU.md §3). Yani (0,1,0) etrafında döndürmek
	// uzvu SALLAMAZ, kendi ekseninde BURAR — silindir uzuvlarda gözle görünmez bile.
	// Aşağıdaki değerler rig'den ÖLÇÜLDÜ: her biri, +açı verildiğinde uzvun ucunu
	// karakterin ÖNÜNE (mesh +Y) götüren eksendir. Kollar Z'de aynalanır, bacaklar aynalanmaz.
	// Rig değişirse buradan güncellenir; kod değişikliği gerekmez.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	// ⚠ 2026-08-26 (karakter v2): kol eksenleri YENİDEN HESAPLANDI. Eski rig'in
	// Kol_L/R kemik çerçevesiyle yenisi arasında 10.15 derece fark var (omuz
	// 55 -> 30 cm daraldı). Eski değerler eski çerçevede ölçülmüştü; yenileri
	// D = M_yeni^-1 * M_eski dönüşümüyle taşındı (Blender'da iki FBX'in bone
	// matrix_local'leri karşılaştırılarak). BACAKLAR ve KafaSoketi 0.00 derece
	// fark gösterdi, o yüzden onlara dokunulmadı.
	FVector LeftArmSwingAxis = FVector(0.6938f, 0.1199f, -0.7101f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FVector RightArmSwingAxis = FVector(0.6938f, -0.1199f, 0.7101f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FVector LeftLegSwingAxis = FVector(1.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FVector RightLegSwingAxis = FVector(1.f, 0.f, 0.f);

	// --- YÜRÜYÜŞ ---

	// Tam hızda bacak salınımının tepe açısı (derece)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait")
	float MaxLegSwing = 26.f;

	// Kolların ters yöndeki salınımı (derece) — insanda kol bacağın tersine gider
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait")
	float MaxArmSwing = 18.f;

	// Gövdenin adımla burulması (derece)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait")
	float TorsoTwist = 4.f;

	// Dururken bile geçerli taban adım frekansı (Hz)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait")
	float BaseStrideFrequency = 0.55f;

	// Hızın adım frekansına katkısı (Hz / (cm/sn)) — koşarken adım sıklaşır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait")
	float StrideFrequencyPerSpeed = 0.0022f;

	// Genliklerin tam açıldığı hız (cm/sn). Karakterin SprintSpeed'i civarı iyi bir değerdir.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait", meta = (ClampMin = "1.0"))
	float ReferenceSpeed = 680.f;

	// Hareket/durma geçişinin yumuşama hızı (büyük = daha ani)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Gait", meta = (ClampMin = "0.1"))
	float BlendSpeed = 6.f;

	// --- GÖVDE SALINIMI (mesh component katmanı) ---

	// Adım başına dikey zıplama (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	float BobAmplitude = 3.2f;

	// Dururken nefes alma salınımı (cm) ve frekansı (Hz)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	float IdleBreathAmplitude = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	float IdleBreathFrequency = 0.32f;

	// Tam hızda öne yatma açısı (derece); 0 = yatma yok
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	float MaxLeanAngle = 5.f;

	// Öne yatmanın mesh-RELATIVE ekseni (mesh yönü ters gelirse buradan çevrilir)
	//
	// ⚠ 2026-08-26 DÜZELTİLDİ: (0,1,0) YANLIŞTI ve hiç PIE'de denenmemişti.
	// Lean, kemiğe değil MESH COMPONENT'ine uygulanıyor (bkz. .cpp'de
	// SetRelativeRotation(Base * LeanDelta)) — yani eksen MESH uzayındadır.
	// UE mesh uzayında karakterin ÖNÜ +Y'dir (Blender'da -Y idi, FBX ekseni
	// çevirisi işareti ters çeviriyor). Dolayısıyla (0,1,0) etrafında dönmek
	// ileri eksen etrafında dönmektir = YANA YATMA (roll). Ölçülen sonuç:
	// +Y etrafında pozitif dönüş üstü mesh +X'e yatırır, mesh +X = dünya -Y =
	// karakterin SOLU. Oyuncu "karakter sola yatık koşuyor" diye bildirdi.
	//
	// Doğrusu sol-sağ ekseni, yani mesh X. İşaret: +X etrafında pozitif dönüş
	// üst ekseni (Z) -Y'ye yatırır, yani GERİYE. Öne yatmak için -X gerekir.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	FVector LeanAxis = FVector(-1.f, 0.f, 0.f);

	// --- IDLE ---

	// Taban poz için opsiyonel idle sequence; atanmazsa referans pozu kullanılır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Idle")
	UAnimSequence* IdleAnimation = nullptr;

	// --- TAŞIMA POZU (elde eşya varken) ---
	// Gerçek FPS'te kamera kafanın içindedir; kollar yanda dururken oyuncu elini GÖREMEZ.
	// Eşya alındığında tutan kol öne kaldırılır ki hem eşya hem el görüş alanına girsin.
	// Girdi olarak AParanormalCharacter::CurrentItem okunur — o zaten Replicated olduğu
	// için poz sunucuda, sahibinde ve diğer client'larda aynı anda doğru görünür.

	// Kapatılırsa kol hiç kaldırılmaz (eşya yine sokete takılır, sadece görünmez kalır)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry")
	bool bEnableCarryPose = true;

	// Eşyayı TUTAN kol. `HoldSocket` de bu kemiğe takılı olmalı — ikisi ayrı düşerse
	// eşya bir kolda, kalkan poz öbür kolda olur.
	//
	// ⚠ İSİM TUZAĞI: mesh BP'de Yaw −90 ile döndürülüyor, bu yüzden mesh +X → dünya −Y.
	// Yani Blender'da "sağ" diye adlandırılan `Kol_R` OYUNDA karakterin SOLUNDA kalıyor.
	// Karakterin GERÇEK sağ kolu `Kol_L`'dir. Değiştirmeden önce iki kere ölç.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry")
	FName CarryArmBone = TEXT("Kol_L");

	// Taşıma dönüşünün ekseni (kemik-LOCAL, CarryArmBone için ölçüldü). Bu eksen+açı
	// çifti eli mesh (−33.5, 42.0, 141.9) — dünya: ileri 42, SAĞ 34, yükseklik 142 —
	// noktasına taşır. O nokta, kameranın (actor 10,0,82 · göz 170 · FOV 100) görüş
	// konisinin EN İÇİNDEKİ erişilebilir noktadır: kadraj 46.3° / 31.3°,
	// sınırlar 50° / 33.8° → %93 pay, kameraya 32 cm.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry")
	FVector CarrySwingAxis = FVector(0.6833f, 0.1199f, -0.7202f);

	// Taşıma dönüşünün açısı (derece).
	// ⚠ ÜÇÜ BİRBİRİNE BAĞLI: kamera konumu + bu eksen/açı + HoldSocket'in dönüşü.
	// Biri değişirse diğer ikisi yeniden hesaplanmalı, yoksa eşya ya kadrajdan çıkar
	// ya da yanlış yöne bakar. Hesabın tamamı: FPS_GOVDE_DEGISIKLIK_NOTU.md §12.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry")
	float CarrySwingAngle = 121.89f;

	// Eşyayı alıp bırakırken pozun oturma hızı (büyük = daha ani)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry", meta = (ClampMin = "0.1"))
	float CarryBlendSpeed = 8.f;

	// Taşırken o kolun yürüyüş salınımı bu oranla kısılır (0 = kol tamamen sabit)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarryArmSwingScale = 0.25f;

	// --- KAMERA GÖRÜŞ KATMANI (birinci şahıs "gözünden bakma" hissi) ---
	//
	// SORUN (2026-08-24): kamera kapsüle bağlı ve HİÇ hareket etmiyordu, oysa
	// UpdateMeshOffset gövdeyi her adımda zıplatıyor. Gövde altında pompalanırken görüş
	// noktası çakılı kalınca beyin bunu "bedenin İÇİNDEyim" diye değil, "bir kuklanın
	// üstünde süzülen kamerayım" diye okuyor. Bu, hiç bob olmamasından DAHA kötüdür,
	// çünkü iki hareket birbirini yalanlar.
	//
	// ÇÖZÜM kamerayı kafa kemiğine bağlamak DEĞİL (o gerçekten mide bulandırır ve
	// ParanormalCharacter.cpp'deki eski yorum bu konuda haklı). Çözüm, gövdenin
	// hareketinin SÖNÜMLENMİŞ BİR KESRİNİ kameraya taşımak.
	//
	// ⚠ NEDEN AdditiveOffset, neden SetRelativeLocation DEĞİL:
	// CameraComp `bUsePawnControlRotation = true` kullanıyor. UCameraComponent::GetCameraView
	// bu bayrak açıkken her kare `SetWorldRotation(PawnViewRotation)` çağırıyor
	// (CameraComponent.cpp:425) — yani component'in relative DÖNÜŞÜNE yazmak boşunadır,
	// bir sonraki karede ezilir. Aynı fonksiyon `bUseAdditiveOffset` açıkken görüşü
	// `AdditiveOffset * ComponentToWorld` ile hesaplıyor (a.g.e.:448), yani kontrol
	// dönüşünden SONRA, kameranın KENDİ uzayında. Bob/sway/roll'un doğru yeri orasıdır.
	// AddAdditiveOffset BİRİKTİRİR (`AdditiveOffset = AdditiveOffset * Transform`), bu
	// yüzden her kare önce ClearAdditiveOffset çağrılır.
	//
	// Offset kamera-YEREL uzayda olduğu için dik aşağı bakarken "dikey" bob dünya
	// uzayında biraz ileri/geriye kayar. Genlikler 1-2 cm olduğu için fark edilmez;
	// UE'nin kendi camera shake'leri de aynı uzayda çalışır.

	// Kapatılırsa kamera tamamen sabit kalır (eski davranış)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bEnableCameraMotion = true;

	// Kameranın gövde bob'unu takip etme ORANI (0 = eski sabit kamera, 1 = gövdeyle birebir).
	// Oran olarak ifade edilmesi bilinçli: aynı StridePhase'ten türediği için gövde ile
	// kamera FAZ OLARAK ASLA AYRIŞAMAZ. BobAmplitude değişirse kamera kendiliğinden uyar.
	// 1'e yaklaştırma — birebir takip, oyuncunun midesini bulandırır.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CameraBobFollow = 0.35f;

	// Adım başına yanal salınım (cm). Gerçek kafa hareketi bir sekiz çizer: dikey bileşen
	// adımda İKİ, yanal bileşen adımda BİR tepe yapar — bu yüzden sin(StridePhase).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraSwayAmplitude = 1.4f;

	// Yanal salınıma eşlik eden yalpalama (derece). Küçük tut; 1°'nin üstü göze batar.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraSwayRoll = 0.5f;

	// Yana kaçarken kameranın hareket yönüne yatması (derece). Bedeni hissettiren asıl ayrıntı.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraStrafeRoll = 1.6f;

	// Dururken nefes (cm) — kamera tamamen ölü kalmasın diye. Frekans gövdeninkiyle aynı.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraBreathAmplitude = 0.35f;

	// Yere inişte çökme (cm) ve o çökmeye eşlik eden bakış eğilmesi (derece)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraLandingDip = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float CameraLandingPitch = 1.8f;

	// Çökmenin TAM açıldığı düşüş hızı (cm/sn). Bunun altındaki inişler orantılı çöker.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "1.0"))
	float CameraLandingReferenceSpeed = 900.f;

	// Çökmenin toparlanma hızı (büyük = daha çabuk düzelir)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.1"))
	float CameraLandingRecoverSpeed = 7.f;

	// Tüm kamera offset'inin yumuşama hızı. Sinyali alçak geçiren süzgeçten geçirir;
	// düşürmek hareketi daha "ağır kafa" yapar, yükseltmek daha keskin.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.1"))
	float CameraSmoothSpeed = 14.f;

protected:
	// Kemik açılarını hesaplayıp anim instance'a yazar
	void UpdateBoneSwings(float MoveAlpha, float Wave, float CarryAlpha);

	// Bob + lean'i mesh component'in relative transform'una uygular.
	// StepBob dışarıdan verilir ki kamera katmanı AYNI değeri kullansın (faz kilidi).
	void UpdateMeshOffset(float DeltaTime, float MoveAlpha, float StepBob);

	// Kamera görüş katmanı: gövde bob'unun sönümlenmiş bir kesrini + sway/roll/iniş
	// çökmesini kameranın AdditiveOffset'ine yazar. Yalnızca yerel oyuncuda çalışır.
	void UpdateCameraOffset(float DeltaTime, float MoveAlpha, float StepBob);

	// Sahibinin elinde eşya var mı? (owner AParanormalCharacter değilse hep false)
	bool IsCarryingItem() const;

	UPROPERTY(Transient)
	ACharacter* OwnerCharacter = nullptr;

	// Taşıma sorgusu için tiplenmiş sahip; owner başka bir ACharacter ise null kalır
	// (component o durumda da çalışmaya devam eder, sadece taşıma pozu devre dışıdır)
	UPROPERTY(Transient)
	class AParanormalCharacter* OwnerParanormal = nullptr;

	UPROPERTY(Transient)
	USkeletalMeshComponent* MeshComp = nullptr;

	UPROPERTY(Transient)
	UCharacterAnimInstance* AnimInstance = nullptr;

	// Mesh'in dokunulmamış relative transform'u: bob/lean HEP bunun üstüne biner,
	// böylece birikmeli kayma (drift) olmaz
	FTransform BaseMeshRelative = FTransform::Identity;

	// Kamera katmanının hedefleri (yumuşatılmış). Offset her kare sıfırdan kurulduğu
	// için relative transform'a hiç dokunulmaz — drift imkânsız, BP'deki kamera konumu
	// yetkili kalır.
	UPROPERTY(Transient)
	class UCameraComponent* CameraComp = nullptr;

	FVector CameraOffsetSmoothed = FVector::ZeroVector;
	float CameraRollSmoothed = 0.f;

	// İniş çökmesi: 0..1 arası, inişte anında dolar, sonra sönümlenir
	float LandingDipAlpha = 0.f;

	// Düşüş sırasındaki en yüksek aşağı hız; inişin şiddetini bu belirler
	float PeakFallSpeed = 0.f;
	bool bWasFalling = false;

	// Adım fazı (radyan) ve yumuşatılmış hareket miktarı (0..1)
	float StridePhase = 0.f;
	float MoveAlphaSmoothed = 0.f;

	// Taşıma pozunun yumuşatılmış miktarı (0..1) — eşya alınca 1'e, bırakınca 0'a gider
	float CarryAlphaSmoothed = 0.f;

	// Nefes salınımının bağımsız zaman ekseni
	float IdleTime = 0.f;
};
