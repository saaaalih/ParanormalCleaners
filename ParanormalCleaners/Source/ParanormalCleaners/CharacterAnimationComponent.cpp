// Fill out your copyright notice in the Description page of Project Settings.

#include "CharacterAnimationComponent.h"
#include "CharacterAnimInstance.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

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
	MeshComp = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
	if (!MeshComp)
	{
		SetComponentTickEnabled(false);
		return;
	}

	// Bob/lean'in sıfır noktası: mesh'in BP'de ayarlanmış hâli
	BaseMeshRelative = MeshComp->GetRelativeTransform();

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

	UpdateBoneSwings(MoveAlphaSmoothed, Wave);
	UpdateMeshOffset(DeltaTime, MoveAlphaSmoothed, Wave);
}

void UCharacterAnimationComponent::UpdateBoneSwings(float MoveAlpha, float Wave)
{
	if (!AnimInstance)
	{
		return;
	}

	AnimInstance->BoneSwings.Reset(5);

	auto AddSwing = [this](FName BoneName, float Angle)
	{
		if (BoneName.IsNone())
		{
			return;
		}

		FProceduralBoneSwing& Swing = AnimInstance->BoneSwings.AddDefaulted_GetRef();
		Swing.BoneName = BoneName;
		Swing.Axis = LimbSwingAxis;
		Swing.Angle = Angle;
	};

	// Bacaklar zıt fazda: biri önde, diğeri arkada
	const float LegAngle = MaxLegSwing * MoveAlpha * Wave;
	AddSwing(LeftLegBone, LegAngle);
	AddSwing(RightLegBone, -LegAngle);

	// Kollar bacakların TERSİNE gider (çapraz yürüyüş): sol kol sağ bacakla eşleşir
	const float ArmAngle = MaxArmSwing * MoveAlpha * Wave;
	AddSwing(LeftArmBone, -ArmAngle);
	AddSwing(RightArmBone, ArmAngle);

	// Gövde adımla hafifçe burulur — tek başına küçük ama yürüyüşü "canlı" yapan detay
	AddSwing(TorsoBone, TorsoTwist * MoveAlpha * Wave);
}

void UCharacterAnimationComponent::UpdateMeshOffset(float DeltaTime, float MoveAlpha, float Wave)
{
	// Mesh fizik simüle ediyorsa (ölüm ragdoll'u, possession savrulması) transform'u
	// fizik sürüyordur — üstüne yazmak hem işe yaramaz hem her karede
	// "Attempting to move a fully simulated skeletal mesh" uyarısı bastırır.
	if (MeshComp->IsSimulatingPhysics())
	{
		return;
	}

	// Adım zıplaması: her ADIMDA bir tepe yapar, yani salınımın İKİ katı frekansta.
	// abs(sin) yerine cos(2x) kullanmak daha yumuşak bir tepe verir.
	const float StepBob = BobAmplitude * MoveAlpha * (1.f - FMath::Cos(2.f * StridePhase)) * 0.5f;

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
