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

	// Uzuvların salınım ekseni (kemik-LOCAL). Bacaklar ters yöne gidiyorsa işareti
	// veya ekseni buradan çevir — kod değişikliği gerekmez.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bones")
	FVector LimbSwingAxis = FVector(0.f, 1.f, 0.f);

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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Bob")
	FVector LeanAxis = FVector(0.f, 1.f, 0.f);

	// --- IDLE ---

	// Taban poz için opsiyonel idle sequence; atanmazsa referans pozu kullanılır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Idle")
	UAnimSequence* IdleAnimation = nullptr;

protected:
	// Kemik açılarını hesaplayıp anim instance'a yazar
	void UpdateBoneSwings(float MoveAlpha, float Wave);

	// Bob + lean'i mesh component'in relative transform'una uygular
	void UpdateMeshOffset(float DeltaTime, float MoveAlpha, float Wave);

	UPROPERTY(Transient)
	ACharacter* OwnerCharacter = nullptr;

	UPROPERTY(Transient)
	USkeletalMeshComponent* MeshComp = nullptr;

	UPROPERTY(Transient)
	UCharacterAnimInstance* AnimInstance = nullptr;

	// Mesh'in dokunulmamış relative transform'u: bob/lean HEP bunun üstüne biner,
	// böylece birikmeli kayma (drift) olmaz
	FTransform BaseMeshRelative = FTransform::Identity;

	// Adım fazı (radyan) ve yumuşatılmış hareket miktarı (0..1)
	float StridePhase = 0.f;
	float MoveAlphaSmoothed = 0.f;

	// Nefes salınımının bağımsız zaman ekseni
	float IdleTime = 0.f;
};
