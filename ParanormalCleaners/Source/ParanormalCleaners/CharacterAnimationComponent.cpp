// Fill out your copyright notice in the Description page of Project Settings.

#include "CharacterAnimationComponent.h"
#include "CharacterAnimInstance.h"
#include "ParanormalCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"

UCharacterAnimationComponent::UCharacterAnimationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	// Kozmetik katman: replike edilecek hiçbir şeyi yok
	SetIsReplicatedByDefault(false);
}

void UCharacterAnimationComponent::BeginPlay()
{
	Super::BeginPlay();

	// Dedicated server'da poz hesaplanmaz
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	// Taşıma pozu için tiplenmiş sahip; başka bir ACharacter ise null kalır ve
	// taşıma sessizce devre dışı olur (component genel amaçlı kalsın)
	OwnerParanormal = Cast<AParanormalCharacter>(OwnerCharacter);
	MeshComp = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
	if (!MeshComp)
	{
		SetComponentTickEnabled(false);
		return;
	}

	// Bob/lean'in sıfır noktası: mesh'in BP'de ayarlanmış hâli
	BaseMeshRelative = MeshComp->GetRelativeTransform();

	// Kamera görüş katmanı yalnızca YEREL oyuncuda anlamlı: uzaktaki karakterlerin
	// kamerası hiç kullanılmıyor, boşuna hesaplanmasın. Sınıfa göre değil tipe göre
	// aranır ki component genel amaçlı kalsın (owner'ın kamerası olmayabilir de).
	if (OwnerCharacter->IsLocallyControlled())
	{
		CameraComp = OwnerCharacter->FindComponentByClass<UCameraComponent>();
	}

	// Animasyon beyni: mesh'e bir ABP ATANMIŞSA ona dokunma (tasarımcının seçimi
	// kazanır — aynı sözleşme UGhostAnimationComponent'te de var). Atanmamışsa
	// ABP'siz prosedürel beyni koddan kurarız.
	if (!MeshComp->GetAnimClass())
	{
		MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		MeshComp->SetAnimInstanceClass(UCharacterAnimInstance::StaticClass());
		AnimInstance = Cast<UCharacterAnimInstance>(MeshComp->GetAnimInstance());

		if (AnimInstance)
		{
			AnimInstance->IdleSequence = IdleAnimation;
		}
	}
	else
	{
		// ABP varsa yine de bizim instance'ımız olabilir (kafa/gövde ayrı kurulumlar)
		AnimInstance = Cast<UCharacterAnimInstance>(MeshComp->GetAnimInstance());
	}
}

void UCharacterAnimationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!OwnerCharacter || !MeshComp)
	{
		return;
	}

	// Girdi olarak SADECE Velocity: zaten replike olduğu için uzaktaki oyuncuların
	// yürüyüşü de doğru olur, ek replikasyon gerekmez
	const FVector Velocity = OwnerCharacter->GetVelocity();
	const float Speed = FVector(Velocity.X, Velocity.Y, 0.f).Size();

	// Hedef hareket miktarı 0..1; ani hız değişimlerinde uzuvlar zıplamasın diye yumuşatılır
	const float TargetAlpha = FMath::Clamp(Speed / FMath::Max(ReferenceSpeed, 1.f), 0.f, 1.f);
	MoveAlphaSmoothed = FMath::FInterpTo(MoveAlphaSmoothed, TargetAlpha, DeltaTime, BlendSpeed);

	// Adım frekansı hızla artar: yürürken ağır, koşarken sık adım
	const float StrideFrequency = BaseStrideFrequency + Speed * StrideFrequencyPerSpeed;
	StridePhase += 2.f * PI * StrideFrequency * DeltaTime;
	StridePhase = FMath::Fmod(StridePhase, 2.f * PI);

	IdleTime += DeltaTime;

	const float Wave = FMath::Sin(StridePhase);

	// Adım zıplaması TEK YERDE hesaplanır ve hem gövdeye hem kameraya aynı değer gider.
	// Bu bir kolaylık değil, ŞART: iki katman ayrı formül kullanırsa faz olarak ayrışır
	// ve tam da düzeltmeye çalıştığımız "gövde ile görüş birbirini yalanlıyor" hissi
	// geri gelir. Her ADIMDA bir tepe yapar, yani salınımın İKİ katı frekansta;
	// abs(sin) yerine cos(2x) daha yumuşak bir tepe verir.
	const float StepBob = BobAmplitude * MoveAlphaSmoothed * (1.f - FMath::Cos(2.f * StridePhase)) * 0.5f;

	// Taşıma pozu: eşya alınıp bırakıldığında kol zıplamasın diye yumuşatılır
	const float TargetCarry = (bEnableCarryPose && IsCarryingItem()) ? 1.f : 0.f;
	CarryAlphaSmoothed = FMath::FInterpTo(CarryAlphaSmoothed, TargetCarry, DeltaTime, CarryBlendSpeed);

	// İniş takibi: düşerken en yüksek aşağı hızı biriktir, yere değdiği KARE çökmeyi tetikle.
	// Movement component üzerinden okunur (ACharacter::Landed'a kanca gerekmesin — component
	// sahibinden bağımsız kalsın).
	const UCharacterMovementComponent* Move = OwnerCharacter->GetCharacterMovement();
	const bool bFalling = Move && Move->IsFalling();
	if (bFalling)
	{
		PeakFallSpeed = FMath::Max(PeakFallSpeed, -Velocity.Z);
	}
	else if (bWasFalling)
	{
		LandingDipAlpha = FMath::Clamp(PeakFallSpeed / CameraLandingReferenceSpeed, 0.f, 1.f);
		PeakFallSpeed = 0.f;
	}
	bWasFalling = bFalling;

	UpdateBoneSwings(MoveAlphaSmoothed, Wave, CarryAlphaSmoothed);
	UpdateMeshOffset(DeltaTime, MoveAlphaSmoothed, StepBob);
	UpdateCameraOffset(DeltaTime, MoveAlphaSmoothed, StepBob);
}

bool UCharacterAnimationComponent::IsCarryingItem() const
{
	// CurrentItem Replicated: sunucu, sahip ve diğer client'lar aynı cevabı alır
	return OwnerParanormal && OwnerParanormal->CurrentItem != nullptr;
}

void UCharacterAnimationComponent::UpdateBoneSwings(float MoveAlpha, float Wave, float CarryAlpha)
{
	if (!AnimInstance)
	{
		return;
	}

	// 5 yürüyüş girdisi + 1 olası taşıma girdisi
	AnimInstance->BoneSwings.Reset(6);

	// Eksen artık kemik BAŞINA veriliyor: bu rig'de her uzvun "ileri" ekseni farklı
	// (kollar Z'de aynalı, bacaklar değil — ölçüldü, bkz. header'daki açıklama).
	auto AddSwing = [this](FName BoneName, const FVector& Axis, float Angle)
	{
		if (BoneName.IsNone())
		{
			return;
		}

		FProceduralBoneSwing& Swing = AnimInstance->BoneSwings.AddDefaulted_GetRef();
		Swing.BoneName = BoneName;
		Swing.Axis = Axis;
		Swing.Angle = Angle;
	};

	// TAŞIMA POZU ÖNCE eklenir. Sebep: UCharacterAnimInstance her girdiyi
	// BoneTM = BoneTM * Delta diye SAĞDAN çarpar, yani SON eklenen İLK uygulanır.
	// Yürüyüş salınımının ekseni dinlenme pozuna göre ölçüldüğü için önce O uygulanmalı;
	// taşıma dönüşü de üstüne binip kolu bütün olarak öne taşımalı.
	if (CarryAlpha > KINDA_SMALL_NUMBER)
	{
		AddSwing(CarryArmBone, CarrySwingAxis, CarrySwingAngle * CarryAlpha);
	}

	// Bacaklar zıt fazda: biri önde, diğeri arkada
	const float LegAngle = MaxLegSwing * MoveAlpha * Wave;
	AddSwing(LeftLegBone, LeftLegSwingAxis, LegAngle);
	AddSwing(RightLegBone, RightLegSwingAxis, -LegAngle);

	// Kollar bacakların TERSİNE gider (çapraz yürüyüş): sol kol sağ bacakla eşleşir.
	// Taşıyan kolda salınım kısılır — eşya elde sallanıp durmasın.
	const float ArmAngle = MaxArmSwing * MoveAlpha * Wave;
	const float CarriedArmScale = FMath::Lerp(1.f, CarryArmSwingScale, CarryAlpha);
	AddSwing(LeftArmBone, LeftArmSwingAxis, -ArmAngle * (LeftArmBone == CarryArmBone ? CarriedArmScale : 1.f));
	AddSwing(RightArmBone, RightArmSwingAxis, ArmAngle * (RightArmBone == CarryArmBone ? CarriedArmScale : 1.f));

	// Gövde adımla hafifçe burulur — tek başına küçük ama yürüyüşü "canlı" yapan detay.
	// Gövde kemiğinin kendi ekseninde burulması İSTENEN etki: bu yüzden yerel Y kullanılır.
	AddSwing(TorsoBone, FVector(0.f, 1.f, 0.f), TorsoTwist * MoveAlpha * Wave);
}

void UCharacterAnimationComponent::UpdateMeshOffset(float DeltaTime, float MoveAlpha, float StepBob)
{
	// Mesh fizik simüle ediyorsa (ölüm ragdoll'u, possession savrulması) transform'u
	// fizik sürüyordur — üstüne yazmak hem işe yaramaz hem her karede
	// "Attempting to move a fully simulated skeletal mesh" uyarısı bastırır.
	if (MeshComp->IsSimulatingPhysics())
	{
		return;
	}

	// StepBob artık TickComponent'te hesaplanıp veriliyor (kamera katmanıyla faz kilidi)

	// Dururken nefes: hareket edince sönümlenir
	const float Breath = IdleBreathAmplitude * (1.f - MoveAlpha) * FMath::Sin(2.f * PI * IdleBreathFrequency * IdleTime);

	FVector NewLocation = BaseMeshRelative.GetLocation();
	NewLocation.Z += StepBob + Breath;
	MeshComp->SetRelativeLocation(NewLocation);

	// Hıza göre öne yatma
	if (!FMath::IsNearlyZero(MaxLeanAngle))
	{
		const FQuat LeanDelta(LeanAxis.GetSafeNormal(), FMath::DegreesToRadians(MaxLeanAngle * MoveAlpha));
		MeshComp->SetRelativeRotation(BaseMeshRelative.GetRotation() * LeanDelta);
	}
}

void UCharacterAnimationComponent::UpdateCameraOffset(float DeltaTime, float MoveAlpha, float StepBob)
{
	if (!CameraComp)
	{
		return;
	}

	// Kapalıyken bir kereliğine temizle: bayrak koşarken kapatılırsa kamera son
	// offset'te asılı kalmasın
	if (!bEnableCameraMotion)
	{
		if (!CameraOffsetSmoothed.IsNearlyZero() || !FMath::IsNearlyZero(CameraRollSmoothed))
		{
			CameraOffsetSmoothed = FVector::ZeroVector;
			CameraRollSmoothed = 0.f;
			CameraComp->ClearAdditiveOffset();
		}
		return;
	}

	// --- DİKEY: gövde bob'unun bir KESRİ ---
	// Kesir olması, iki katmanın aynı StepBob'tan türemesiyle birlikte, gövde ile görüşün
	// her zaman aynı fazda olmasını garanti eder.
	float OffsetZ = StepBob * CameraBobFollow;

	// Dururken nefes: kamera tamamen ölü kalmasın. Gövdedekiyle aynı frekans/faz.
	OffsetZ += CameraBreathAmplitude * (1.f - MoveAlpha) * FMath::Sin(2.f * PI * IdleBreathFrequency * IdleTime);

	// --- YANAL: adımda BİR tepe (kafanın çizdiği sekizin geniş ekseni) ---
	const float SwayWave = FMath::Sin(StridePhase);
	const float OffsetY = CameraSwayAmplitude * MoveAlpha * SwayWave;

	// --- YALPA ---
	// (a) yanal salınıma eşlik eden küçük yalpa
	float Roll = CameraSwayRoll * MoveAlpha * SwayWave;

	// (b) yana kaçarken hareket yönüne yatma. Bedeni hissettiren asıl ayrıntı budur:
	// görüş noktası harekete TEPKİ verir, sadece taşınmaz.
	const FVector Velocity = OwnerCharacter->GetVelocity();
	const float LateralSpeed = FVector::DotProduct(Velocity, OwnerCharacter->GetActorRightVector());
	const float StrafeAlpha = FMath::Clamp(LateralSpeed / FMath::Max(ReferenceSpeed, 1.f), -1.f, 1.f);

	// İşaret: kamera-yerel +X ileri, +Y sağ, +Z yukarı. +X etrafında pozitif dönüş sağ
	// tarafı KALDIRIR, yani sağa kaçarken sağa yatmak için NEGATİF roll gerekir.
	// Ters yöne yatma (bazı oyunların tercihi) isteniyorsa CameraStrafeRoll'a negatif
	// değer ver — kod değişikliği gerekmez.
	Roll -= CameraStrafeRoll * StrafeAlpha;

	// --- SÜZGEÇ ---
	// Her şey alçak geçiren süzgeçten geçer: ani hız/yön değişimlerinde görüş zıplamaz.
	// Süzgeç, iniş çökmesinden ÖNCE uygulanır — çökmenin keskin başlangıcı korunsun.
	const FVector TargetOffset(0.f, OffsetY, OffsetZ);
	CameraOffsetSmoothed = FMath::VInterpTo(CameraOffsetSmoothed, TargetOffset, DeltaTime, CameraSmoothSpeed);
	CameraRollSmoothed = FMath::FInterpTo(CameraRollSmoothed, Roll, DeltaTime, CameraSmoothSpeed);

	// --- İNİŞ ÇÖKMESİ ---
	// TickComponent yere değen karede LandingDipAlpha'yı ANINDA doldurur (darbe keskin
	// olmalı), burada yumuşakça toparlanır.
	LandingDipAlpha = FMath::FInterpTo(LandingDipAlpha, 0.f, DeltaTime, CameraLandingRecoverSpeed);

	FVector FinalOffset = CameraOffsetSmoothed;
	FinalOffset.Z -= CameraLandingDip * LandingDipAlpha;

	// Çökerken bakış hafifçe aşağı eğilir (dizini kırıp yere bakma refleksi).
	// UE'de pozitif Pitch YUKARI baktırır, o yüzden negatif.
	const float Pitch = -CameraLandingPitch * LandingDipAlpha;

	// ⚠ AddAdditiveOffset BİRİKTİRİR (AdditiveOffset = AdditiveOffset * Transform),
	// bu yüzden her kare önce temizlenmeli — yoksa offset katlanarak büyür.
	// FOV'a dokunmuyoruz (ikinci parametre 0).
	CameraComp->ClearAdditiveOffset();
	CameraComp->AddAdditiveOffset(FTransform(FRotator(Pitch, 0.f, CameraRollSmoothed), FinalOffset), 0.f);
}
