// Fill out your copyright notice in the Description page of Project Settings.


#include "GhostAnimationComponent.h"
#include "GhostAnimInstance.h"
#include "ParanormalCreature.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"

UGhostAnimationComponent::UGhostAnimationComponent()
{
	// Görsel katman her karede mesh transform'unu sürer; dedicated server'da BeginPlay kapatır
	PrimaryComponentTick.bCanEverTick = true;

	// Kozmetik component: hiçbir şey replike etmez (bkz. header)
	SetIsReplicatedByDefault(false);

	IdleAnimation = nullptr;

	FloatHeight = 25.f;
	HoverAmplitude = 12.f;
	HoverFrequency = 0.6f;
	ChaseFrequencyMultiplier = 2.f;

	LeanForwardAngle = 14.f;
	TurnRollAngle = 8.f;
	LeanInterpSpeed = 6.f;

	StunJitterAmplitude = 3.f;
	StunJitterFrequency = 24.f;

	AttackLungeBackDistance = 15.f;
	AttackLungeForwardDistance = 40.f;
	AttackLungeRecoverTime = 0.25f;

	// Kol/pençe: sağ kol kalkar (50°), vuruşta savrulur (-45°); parmaklar wind-up'ta
	// açılır (20°), vuruşta pençe gibi kapanır (35°). Kemik adları iskeletten doğrulandı
	// (hayalet_UE5_yenilenmis_Skeleton). Dönüşler kemik-LOCAL uzayda (parmaklarla aynı
	// yöntem — eklemden kopma imkânsız); yön beğenilmezse eksen/işaret BP'den değişir.
	ArmRaiseAngle = 50.f;
	ArmStrikeAngle = -45.f;
	FingerSplayAngle = 20.f;
	FingerClawAngle = 35.f;
	WindupHoldGraceTime = 0.25f;
	AttackWhiffRecoverTime = 0.3f;
	AttackArmBones = { TEXT("Hayalet_Kol_Sag") };
	AttackFingerBones = {
		TEXT("Hayalet_Parmak_Sag"),
		TEXT("Hayalet_Parmak_Sag_0"),
		TEXT("Hayalet_Parmak_Sag_1"),
		TEXT("Hayalet_Parmak_Sag_2"),
		TEXT("Hayalet_Parmak_Sag_3")
	};
	ArmSwingAxis = FVector(0.f, 1.f, 0.f);

	BanishDuration = 1.6f;
	BanishSpinRate = 540.f;
	BanishSinkDepth = 60.f;

	PossessTransitionTime = 0.35f;
}

void UGhostAnimationComponent::BeginPlay()
{
	Super::BeginPlay();

	// Dedicated server'da görüntü yok — katman tamamen kapanır (çağıranlar IsVisualActive
	// ile anlar ve görselsiz yola düşer)
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	OwnerCreature = Cast<AParanormalCreature>(GetOwner());
	MeshComp = OwnerCreature ? OwnerCreature->GetMesh() : nullptr;

	if (!OwnerCreature || !MeshComp)
	{
		SetComponentTickEnabled(false);
		return;
	}

	// Tasarımcının BP'de kurduğu taban transform'u cache'le: tüm animasyon bunun
	// ÜZERİNE offset/çarpım olarak biner, asla ezmez. (Runtime'da BP mesh scale
	// değiştirirse bu taban bayatlar — bilinen sınır, boyut ayarı spawn öncesi yapılır.)
	BaseRelativeLocation = MeshComp->GetRelativeLocation();
	BaseRelativeRotation = MeshComp->GetRelativeRotation().Quaternion();
	BaseRelativeScale = MeshComp->GetRelativeScale3D();

	PrevOwnerYaw = OwnerCreature->GetActorRotation().Yaw;
	bVisualActive = true;

	// Animasyon beyni: mesh'te ABP atanmamışsa (mevcut kurulum) UGhostAnimInstance koddan
	// bağlanır — idle loop'u da kol/pençe kemik animasyonunu da o üretir, ABP asset'i gerekmez.
	// Tasarımcı BP'de KENDİ ABP'sini atadıysa ona saygı: idle eski single-node yoluyla
	// oynatılır, kemik animasyonu devre dışı kalır (prosedürel gövde katmanı yine çalışır).
	if (!MeshComp->GetAnimClass())
	{
		MeshComp->SetAnimInstanceClass(UGhostAnimInstance::StaticClass());
		GhostAnimInstance = Cast<UGhostAnimInstance>(MeshComp->GetAnimInstance());

		if (GhostAnimInstance)
		{
			// Statik konfig bir kez yazılır; anlık açılar her tick PushBoneAnimInputs'la
			GhostAnimInstance->IdleSequence = IdleAnimation;
			GhostAnimInstance->ArmBoneNames = AttackArmBones;
			GhostAnimInstance->FingerBoneNames = AttackFingerBones;
			GhostAnimInstance->ArmSwingAxis = ArmSwingAxis;
		}
	}
	else if (IdleAnimation)
	{
		MeshComp->PlayAnimation(IdleAnimation, /*bLooping=*/true);
	}
}

void UGhostAnimationComponent::PushBoneAnimInputs()
{
	if (!GhostAnimInstance)
	{
		return;
	}

	GhostAnimInstance->ArmSwingAngle = CurrentArmSwing;
	GhostAnimInstance->FingerCurlAngle = CurrentFingerCurl;
	GhostAnimInstance->ArmSwingAxis = ArmSwingAxis;
}

float UGhostAnimationComponent::GetSpeedRatio() const
{
	if (!OwnerCreature || OwnerCreature->ChaseSpeed <= 0.f)
	{
		return 0.f;
	}

	// Velocity her makinede mevcut (ReplicatedMovement) — AI durumu replike etmeden
	// "kovalıyor mu" bilgisi hızdan türetilir (Wander 200 -> ~0.38, Chase 520 -> 1.0)
	const float Speed2D = OwnerCreature->GetVelocity().Size2D();
	return FMath::Clamp(Speed2D / OwnerCreature->ChaseSpeed, 0.f, 1.f);
}

void UGhostAnimationComponent::ApplyMeshTransform(const FVector& LocalOffset, const FRotator& LocalDeltaRot, float ScaleFactor)
{
	// Delta rotasyon PARENT (kapsül/aktör) uzayında uygulanır: pitch = aktörün sağ ekseni
	// etrafında öne yatma, roll = ileri ekseni etrafında yan yatma. Mesh'in kendi taban
	// rotasyonu (tipik -90 yaw) korunur.
	MeshComp->SetRelativeLocation(BaseRelativeLocation + LocalOffset);
	MeshComp->SetRelativeRotation(LocalDeltaRot.Quaternion() * BaseRelativeRotation);
	MeshComp->SetRelativeScale3D(BaseRelativeScale * ScaleFactor);
}

void UGhostAnimationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bVisualActive || !MeshComp || !OwnerCreature)
	{
		return;
	}

	// Öncelik makinesi: banish her şeyi ezer > possession geçişleri > gizli bekleme >
	// (gövde possession'da: hiçbir şey) > stun titremesi > normal süzülme
	switch (Transition)
	{
	case EGhostTransition::BanishDissolve:
		TickBanishDissolve(DeltaTime);
		return;
	case EGhostTransition::PossessVanish:
	case EGhostTransition::PossessAppear:
		TickPossessTransition(DeltaTime);
		return;
	case EGhostTransition::Hidden:
		return;
	default:
		break;
	}

	if (OwnerCreature->IsPossessing())
	{
		return; // gövde gizli; OnRep geldiğinde StartPossessionVanish zaten çağrılmış olur
	}

	if (OwnerCreature->IsStunned())
	{
		TickStunJitter(DeltaTime);
		return;
	}

	TickLocomotion(DeltaTime);
}

void UGhostAnimationComponent::TickLocomotion(float DeltaTime)
{
	const float SpeedRatio = GetSpeedRatio();

	// --- Hover: faz birikimli — hız değişince frekans sıçramadan kayar ---
	const float Frequency = HoverFrequency * (1.f + (ChaseFrequencyMultiplier - 1.f) * SpeedRatio);
	HoverPhase += DeltaTime * Frequency * 2.f * PI;
	const float BobZ = FMath::Sin(HoverPhase) * HoverAmplitude;

	// --- Lean: öne yatma hızdan, yana yatma yaw değişim hızından ---
	const float CurrentYaw = OwnerCreature->GetActorRotation().Yaw;
	const float YawRate = DeltaTime > 0.f ? FMath::FindDeltaAngleDegrees(PrevOwnerYaw, CurrentYaw) / DeltaTime : 0.f;
	PrevOwnerYaw = CurrentYaw;

	// RotationRate tavanı 400 der/sn (bkz. ParanormalCreature ctor) — normalize edip tavana kırp.
	// İşaret: sağa dönüş (pozitif yaw) sağa yatış = pozitif roll.
	const float TargetRoll = FMath::Clamp(YawRate / 400.f, -1.f, 1.f) * TurnRollAngle;
	// Öne yatma = negatif pitch (burun aşağı)
	const float TargetPitch = -LeanForwardAngle * SpeedRatio;

	CurrentLeanPitch = FMath::FInterpTo(CurrentLeanPitch, TargetPitch, DeltaTime, LeanInterpSpeed);
	CurrentLeanRoll = FMath::FInterpTo(CurrentLeanRoll, TargetRoll, DeltaTime, LeanInterpSpeed);

	// --- Saldırı overlay'i: gövde lunge'ı + kol kalkışı/savurması + pençe (parent-X = ileri) ---
	switch (LungePhase)
	{
	case ELungePhase::Windup:
	{
		LungeElapsed += DeltaTime;
		const float Alpha = LungeWindupTime > 0.f ? FMath::Clamp(LungeElapsed / LungeWindupTime, 0.f, 1.f) : 1.f;
		// Yay gerilir: gövde kademeli geriye (ease-in), kol yukarı kalkar, pençe açılır
		CurrentLungeOffset = -AttackLungeBackDistance * Alpha * Alpha;
		CurrentArmSwing = ArmRaiseAngle * Alpha;
		CurrentFingerCurl = -FingerSplayAngle * Alpha;
		if (Alpha >= 1.f)
		{
			// Gerilme bitti: vuruş sinyalini KISA süre bekle (multicast gecikmesi payı)
			LungePhase = ELungePhase::WindupHold;
			LungeElapsed = 0.f;
		}
		break;
	}
	case ELungePhase::WindupHold:
	{
		// Kol kalkık, vuruş sinyali bekleniyor. Sinyal gelmezse (sunucu saldırıyı iptal
		// etti: hedef kaçtı/stun/possession) Whiff'e geç — v3 ÖNCESİ BUG: bu faz yoktu,
		// iptal edilen saldırıda kol sonsuza dek kalkık donuyordu.
		LungeElapsed += DeltaTime;
		CurrentLungeOffset = -AttackLungeBackDistance;
		CurrentArmSwing = ArmRaiseAngle;
		CurrentFingerCurl = -FingerSplayAngle;
		if (LungeElapsed >= WindupHoldGraceTime)
		{
			LungePhase = ELungePhase::Whiff;
			LungeElapsed = 0.f;
		}
		break;
	}
	case ELungePhase::Whiff:
	{
		// Boşa salladı: kalkık pozdan yumuşakça tabana dön (vuruş FX'i yok — doğru his)
		LungeElapsed += DeltaTime;
		const float Alpha = AttackWhiffRecoverTime > 0.f ? FMath::Clamp(LungeElapsed / AttackWhiffRecoverTime, 0.f, 1.f) : 1.f;
		CurrentLungeOffset = -AttackLungeBackDistance * (1.f - Alpha);
		CurrentArmSwing = ArmRaiseAngle * (1.f - Alpha);
		CurrentFingerCurl = -FingerSplayAngle * (1.f - Alpha);
		if (Alpha >= 1.f)
		{
			LungePhase = ELungePhase::None;
			CurrentLungeOffset = 0.f;
			CurrentArmSwing = 0.f;
			CurrentFingerCurl = 0.f;
		}
		break;
	}
	case ELungePhase::Recover:
	{
		LungeElapsed += DeltaTime;
		const float Alpha = AttackLungeRecoverTime > 0.f ? FMath::Clamp(LungeElapsed / AttackLungeRecoverTime, 0.f, 1.f) : 1.f;
		// Vuruş anında gövde öne fırlamış, kol savrulmuş, pençe kapanmıştı; yumuşakça tabana dön
		CurrentLungeOffset = AttackLungeForwardDistance * (1.f - Alpha);
		CurrentArmSwing = ArmStrikeAngle * (1.f - Alpha);
		CurrentFingerCurl = FingerClawAngle * (1.f - Alpha);
		if (Alpha >= 1.f)
		{
			LungePhase = ELungePhase::None;
			CurrentLungeOffset = 0.f;
			CurrentArmSwing = 0.f;
			CurrentFingerCurl = 0.f;
		}
		break;
	}
	default:
		break;
	}

	ApplyMeshTransform(
		FVector(CurrentLungeOffset, 0.f, FloatHeight + BobZ),
		FRotator(CurrentLeanPitch, 0.f, CurrentLeanRoll),
		1.f);

	PushBoneAnimInputs();
}

void UGhostAnimationComponent::TickStunJitter(float DeltaTime)
{
	// Hover ASKIDA: taban yükseklikte kalır (bobbing yok), üstüne yüksek frekanslı
	// X-Y titremesi biner — "zincirlenmiş, çırpınıyor" hissi
	const float Time = GetWorld()->GetTimeSeconds();
	const float Omega = StunJitterFrequency * 2.f * PI;
	const float JitterX = FMath::Sin(Time * Omega) * StunJitterAmplitude;
	const float JitterY = FMath::Cos(Time * Omega * 1.13f) * StunJitterAmplitude;

	// Yatışlar da sıfıra dönsün (donmuş hayalet öne eğik kalmasın)
	CurrentLeanPitch = FMath::FInterpTo(CurrentLeanPitch, 0.f, DeltaTime, LeanInterpSpeed);
	CurrentLeanRoll = FMath::FInterpTo(CurrentLeanRoll, 0.f, DeltaTime, LeanInterpSpeed);

	// Stun, saldırı overlay'ini (gövde + kol/pençe) iptal eder (görsel çelişki olmasın)
	LungePhase = ELungePhase::None;
	CurrentLungeOffset = 0.f;
	CurrentArmSwing = 0.f;
	CurrentFingerCurl = 0.f;

	ApplyMeshTransform(
		FVector(JitterX, JitterY, FloatHeight),
		FRotator(CurrentLeanPitch, 0.f, CurrentLeanRoll),
		1.f);

	PushBoneAnimInputs();
}

void UGhostAnimationComponent::TickPossessTransition(float DeltaTime)
{
	TransitionElapsed += DeltaTime;
	const float Alpha = PossessTransitionTime > 0.f ? FMath::Clamp(TransitionElapsed / PossessTransitionTime, 0.f, 1.f) : 1.f;

	if (Transition == EGhostTransition::PossessVanish)
	{
		// Küçülerek + hafif yükselerek kaybol ("eşyaya emiliyor")
		const float ScaleFactor = FMath::Max(1.f - Alpha, 0.02f);
		ApplyMeshTransform(FVector(0.f, 0.f, FloatHeight + Alpha * 20.f), FRotator::ZeroRotator, ScaleFactor);

		if (Alpha >= 1.f)
		{
			// Görsel bitti: aktörü şimdi gizle (oynanış - collision/hareket - zaten
			// ApplyPossessionVisuals'ta ANINDA kapatılmıştı)
			OwnerCreature->SetActorHiddenInGame(true);
			ApplyMeshTransform(FVector(0.f, 0.f, FloatHeight), FRotator::ZeroRotator, 1.f);
			Transition = EGhostTransition::Hidden;
		}
	}
	else // PossessAppear
	{
		// Küçükten büyüyerek belir ("yeniden maddeleşme")
		const float ScaleFactor = FMath::Max(Alpha, 0.05f);
		ApplyMeshTransform(FVector(0.f, 0.f, FloatHeight), FRotator::ZeroRotator, ScaleFactor);

		if (Alpha >= 1.f)
		{
			Transition = EGhostTransition::None;
		}
	}
}

void UGhostAnimationComponent::TickBanishDissolve(float DeltaTime)
{
	TransitionElapsed += DeltaTime;
	const float Alpha = BanishDuration > 0.f ? FMath::Clamp(TransitionElapsed / BanishDuration, 0.f, 1.f) : 1.f;

	// Hızlanan spin: başta yavaş, sona doğru girdap gibi (alpha ile çarpılan oran)
	BanishYaw += BanishSpinRate * Alpha * DeltaTime;

	// Küçül (ease: sona doğru hızlanır) + zemine bat
	const float ScaleFactor = FMath::Max(FMath::Pow(1.f - Alpha, 1.5f), 0.01f);
	const float ZOffset = FloatHeight * (1.f - Alpha) - BanishSinkDepth * Alpha;

	ApplyMeshTransform(FVector(0.f, 0.f, ZOffset), FRotator(0.f, BanishYaw, 0.f), ScaleFactor);

	if (Alpha >= 1.f)
	{
		// Mesh görsel olarak yok oldu; aktörün kendisini SetLifeSpan(8) temizleyecek
		OwnerCreature->SetActorHiddenInGame(true);
		Transition = EGhostTransition::Hidden;
	}
}

void UGhostAnimationComponent::NotifyAttackWindup(float WindupTime)
{
	if (!bVisualActive)
	{
		return;
	}

	LungePhase = ELungePhase::Windup;
	LungeElapsed = 0.f;
	LungeWindupTime = FMath::Max(WindupTime, 0.01f);
}

void UGhostAnimationComponent::NotifyAttackImpact()
{
	if (!bVisualActive)
	{
		return;
	}

	// Vuruş ANLIK: gövde öne fırlar, kol savrulur, pençe kapanır (sertlik hissi);
	// Recover fazı hepsini yumuşakça tabana döndürür
	LungePhase = ELungePhase::Recover;
	LungeElapsed = 0.f;
	CurrentLungeOffset = AttackLungeForwardDistance;
	CurrentArmSwing = ArmStrikeAngle;
	CurrentFingerCurl = FingerClawAngle;
	PushBoneAnimInputs();
}

void UGhostAnimationComponent::StartPossessionVanish()
{
	if (!bVisualActive || Transition == EGhostTransition::BanishDissolve)
	{
		return;
	}

	Transition = EGhostTransition::PossessVanish;
	TransitionElapsed = 0.f;
	LungePhase = ELungePhase::None;
	CurrentLungeOffset = 0.f;
	CurrentArmSwing = 0.f;
	CurrentFingerCurl = 0.f;
	PushBoneAnimInputs();
}

void UGhostAnimationComponent::StartPossessionAppear()
{
	if (!bVisualActive || Transition == EGhostTransition::BanishDissolve)
	{
		return;
	}

	Transition = EGhostTransition::PossessAppear;
	TransitionElapsed = 0.f;
}

void UGhostAnimationComponent::StartBanishDissolve()
{
	if (!bVisualActive)
	{
		return;
	}

	// Banish her geçişi ezer (vanish/appear ortasında def edilse bile)
	Transition = EGhostTransition::BanishDissolve;
	TransitionElapsed = 0.f;
	BanishYaw = 0.f;
	LungePhase = ELungePhase::None;
	CurrentLungeOffset = 0.f;
	CurrentArmSwing = 0.f;
	CurrentFingerCurl = 0.f;
	PushBoneAnimInputs();
}
