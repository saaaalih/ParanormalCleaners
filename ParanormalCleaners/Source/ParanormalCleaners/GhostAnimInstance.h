// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "GhostAnimInstance.generated.h"

class UAnimSequence;
class UGhostAnimInstance;

// UGhostAnimInstance'ın worker-thread tarafı: pozu BURASI üretir.
// Evaluate akışı: idle sequence'tan taban poz (yoksa ref poz) → kol ve parmak
// kemiklerine kemik-LOCAL delta dönüşler (savurma + pençe kıvrımı).
// Değerler PreUpdate'te (game thread) instance'tan kopyalanır — thread-safe desen.
struct FGhostAnimInstanceProxy : public FAnimInstanceProxy
{
	FGhostAnimInstanceProxy() = default;
	FGhostAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	// Game thread'den kopyalanan girdiler (bkz. PreUpdate)
	UAnimSequence* IdleSequence = nullptr;
	float ArmSwingAngle = 0.f;
	float FingerCurlAngle = 0.f;
	TArray<FName> ArmBoneNames;
	TArray<FName> FingerBoneNames;
	FVector ArmSwingAxis = FVector(0.f, 1.f, 0.f);

	// Idle loop'un birikimli zamanı (proxy'de yaşar; sequence uzunluğuna göre sarılır)
	float IdleTime = 0.f;
};

// Hayalet iskeletinin ABP'SİZ animasyon beyni: WBP/ABP asset'i olmadan, tamamen koddan
// (1) idle sequence'ı loop'lar, (2) saldırıda kol kemiğini component-space'te savurur ve
// parmak kemiklerini pençe gibi açıp kapar. Girdileri her tick UGhostAnimationComponent
// besler (açı hesapları orada — bu sınıf yalnızca verilen açıyı iskelete uygular).
//
// Kemik adları/ekseni component'ten push'lanır (BP'de düzenlenebilir): hayalet rig'i
// değişirse C++'a dokunmadan yeni adlar yazılır; eksen/işaret ters gelirse Axis/açı
// işareti BP'den çevrilir.
UCLASS()
class PARANORMALCLEANERS_API UGhostAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// --- GİRDİLER (UGhostAnimationComponent yazar; UPROPERTY = GC koruması) ---

	// Taban poz kaynağı; null ise ref poz kullanılır
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Ghost")
	UAnimSequence* IdleSequence = nullptr;

	// Kol savurma açısı (derece, kemik-LOCAL uzayda, ArmSwingAxis etrafında).
	// Pozitif = wind-up kalkışı, negatif = vuruş savurması (işaretler rig'e göre BP'den çevrilebilir)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Ghost")
	float ArmSwingAngle = 0.f;

	// Parmak kıvrım açısı (derece, her parmak kemiğinin local ekseninde — zincirde birikir).
	// Negatif = pençe açılır (wind-up), pozitif = pençe kapanır (vuruş)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Ghost")
	float FingerCurlAngle = 0.f;

	// Savrulacak kol kemikleri (vars. sağ kol; sol da eklenirse çift kol saldırısı olur)
	UPROPERTY(Transient)
	TArray<FName> ArmBoneNames;

	// Pençe parmak kemikleri (ebeveyn + boğumlar; olmayan adlar sessizce atlanır)
	UPROPERTY(Transient)
	TArray<FName> FingerBoneNames;

	// Kol savurmasının kemik-LOCAL ekseni (parmak kıvrımıyla aynı uzay; component push'lar)
	UPROPERTY(Transient)
	FVector ArmSwingAxis = FVector(0.f, 1.f, 0.f);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override
	{
		return new FGhostAnimInstanceProxy(this);
	}
};
