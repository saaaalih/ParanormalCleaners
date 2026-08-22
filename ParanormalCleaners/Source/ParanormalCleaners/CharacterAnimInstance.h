// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimInstance.generated.h"

class UAnimSequence;

// Tek bir kemiğe uygulanacak local-space açı. Kemik adı ve eksen VERİ olarak gelir:
// rig değişirse (yeni kemik adları) C++'a dokunmadan BP'den güncellenir.
USTRUCT()
struct FProceduralBoneSwing
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	FName BoneName;

	// Kemik-LOCAL dönüş ekseni
	UPROPERTY(Transient)
	FVector Axis = FVector(0.f, 1.f, 0.f);

	// Derece
	UPROPERTY(Transient)
	float Angle = 0.f;
};

// Worker-thread tarafı: pozu burası üretir. Taban poz (idle sequence ya da ref poz)
// üzerine kemik-LOCAL delta dönüşler biner.
//
// LOCAL space bilinçli bir tercihtir: hayalet rig'inde component-space dönüşüm kolu
// eklemden koparmıştı (bkz. GhostAnimInstance.cpp'deki v4 dersi). Local dönüş
// translation'a hiç dokunmaz — kemik eklem yerinden ayrılamaz.
struct FCharacterAnimInstanceProxy : public FAnimInstanceProxy
{
	FCharacterAnimInstanceProxy() = default;
	FCharacterAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	// Game thread'den kopyalanan girdiler
	UAnimSequence* IdleSequence = nullptr;
	TArray<FProceduralBoneSwing> BoneSwings;

	// Idle loop'un birikimli zamanı
	float IdleTime = 0.f;
};

// Oyuncu karakterinin ABP'SİZ animasyon beyni. Karakter rig'i 8 kemiklik stilize bir
// rig (Kok / Govde / Gogus / KafaSoketi / Kol_L / Kol_R / Bacak_L / Bacak_R) ve uzuvlar
// TEK kemik: Mannequin animasyonlarını retarget etmek burada robotik durur, o yüzden
// yürüyüş/koşu koddan üretilir (aynı gerekçe: bkz. UGhostAnimInstance).
//
// Bu sınıf HESAP YAPMAZ: açıları UCharacterAnimationComponent hesaplar, burası
// yalnızca iskelete uygular.
UCLASS()
class PARANORMALCLEANERS_API UCharacterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Taban poz kaynağı; null ise referans pozu kullanılır (mevcut kurulum)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Character Anim")
	UAnimSequence* IdleSequence = nullptr;

	// Bu kare uygulanacak kemik açıları (component her tick yazar)
	UPROPERTY(Transient)
	TArray<FProceduralBoneSwing> BoneSwings;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override
	{
		return new FCharacterAnimInstanceProxy(this);
	}
};
