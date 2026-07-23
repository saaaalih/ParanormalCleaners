// Fill out your copyright notice in the Description page of Project Settings.


#include "ThrowableComponent.h"
#include "InteractableItem.h"
#include "ParanormalNoiseEmitter.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "DrawDebugHelpers.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"

UThrowableComponent::UThrowableComponent()
{
	// Rotasyon fiziğin kendi entegrasyonuna bırakıldığı için (bkz. Throw()) bu component'in
	// per-frame çalışması gerekmiyor.
	PrimaryComponentTick.bCanEverTick = false;

	// Kırılmayı client'lara yaymak için MulticastBreak RPC'si kullanılır; component replike olmalı
	// (owner AInteractableItem zaten bReplicates=true).
	SetIsReplicatedByDefault(true);

	ThrowSpeed = 1200.f;
	ThrowDamage = 25.f;

	// Varsayılan: fırlatılan eşyanın ucu atış yönüne baksın (bıçak/mızrak beklenen davranış)
	bAlignToThrowDirection = true;

	// Varsayılan: eşya yalnızca fırlatıldığında hasar verir (şişe/tava davranışı). Bıçak gibi
	// "dokunması da acıtan" eşyalarda bDealContactDamage BP'den açılır.
	bDealContactDamage = false;
	ContactDamage = 10.f;
	ThrownImpactSpeed = 300.f;

	bSpinWhileThrown = false;
	SpinSpeedDegrees = 720.f;

	bUseDirectionalDamage = false;
	HandleZoneLength = 15.f;
	BladeAxis = EAxis::X;
	HandleHitDamage = 0.f;
	bDebugDrawHits = false;

	bStickOnHit = false;

	bBreakOnImpact = false;
	BreakImpactSpeed = 250.f;
	bHasBroken = false;

	bSpawnTrailOnThrow = false;
	TrailEffect = nullptr;
	ActiveTrailComponent = nullptr;

	ImpactNoiseLoudness = 1.5f;
	ImpactNoiseCooldown = 0.5f;
	LastImpactNoiseTime = -100.f;

	bSuspended = false;
}

FVector UThrowableComponent::GetLocalBladeAxisVector() const
{
	switch (BladeAxis)
	{
	case EAxis::Y: return FVector::RightVector;
	case EAxis::Z: return FVector::UpVector;
	case EAxis::X:
	default: return FVector::ForwardVector;
	}
}

void UThrowableComponent::BeginPlay()
{
	Super::BeginPlay();

	UPrimitiveComponent* Prim = GetOwnerPrimitive();
	if (!Prim) return;

	// Fırlatıldığında sekme/çarpma hasarını tetiklemek için Hit event'lerini aç
	Prim->SetNotifyRigidBodyCollision(true);
	Prim->OnComponentHit.AddDynamic(this, &UThrowableComponent::OnOwnerHit);

	if (bSpinWhileThrown)
	{
		// Mesh'in gerçek Center of Mass'ı pivottan uzaksa (örn. kabza/ağız dengesiz dağılmışsa),
		// fizik matematiksel olarak doğru eksende dönse bile görsel olarak "garip/dengesiz" tumbling
		// gibi görünür. COMNudge, hesaplanan COM'a EKLENEN bir offset (bkz. Engine/BodyUtils.cpp:
		// MassProps.CenterOfMass += COMNudgeInActorSpace) — bunu -LocalCOM vererek etkin COM'u
		// pivota (genelde kabzaya yakın, socket'e snap ettiği nokta) çekiyoruz. Kütle dağılımına ait
		// sabit bir özellik olduğu için her fırlatmada değil, burada bir kez uygulanır.
		const FVector WorldCOM = Prim->GetCenterOfMass();
		const FVector LocalCOM = Prim->GetComponentTransform().InverseTransformPosition(WorldCOM);
		Prim->SetCenterOfMass(-LocalCOM);
	}
}

UPrimitiveComponent* UThrowableComponent::GetOwnerPrimitive() const
{
	AActor* Owner = GetOwner();
	return Owner ? Cast<UPrimitiveComponent>(Owner->GetRootComponent()) : nullptr;
}

void UThrowableComponent::StopTrail()
{
	if (ActiveTrailComponent)
	{
		ActiveTrailComponent->DestroyComponent();
		ActiveTrailComponent = nullptr;
	}
}

void UThrowableComponent::Throw(FVector Direction)
{
	AActor* Owner = GetOwner();
	UPrimitiveComponent* Prim = GetOwnerPrimitive();
	if (!Owner || !Owner->HasAuthority() || !Prim) return;

	// Drop'tan ÖNCE (attach hâlâ dururken) fırlatanın controller'ını yakala; çarpma anında
	// EventInstigator olarak kullanılacak (bkz. OnOwnerHit)
	if (APawn* HolderPawn = Cast<APawn>(Owner->GetAttachParentActor()))
	{
		ThrowerController = HolderPawn->GetController();
	}

	// Mevcut Drop() akışını tekrar yazmak yerine olduğu gibi kullanılır: attach/collision/fizik
	// sıfırlama sorumluluğu hâlâ Item'ın kendisinde. Bu component sadece "kimin sahibi olduğunu bilir",
	// Drop'un nasıl çalıştığını bilmez/bilmemeli.
	if (AInteractableItem* Item = Cast<AInteractableItem>(Owner))
	{
		Item->Drop();
	}

	// UÇ, fırlatma yönüne baksın: BladeAxis'i Direction'a hizala. Fizik SİMÜLE EDEN bir gövdede
	// bunu güvenle yapmanın yolu ETeleportType::TeleportPhysics'tir — dönüşü "ışınlama" olarak işler,
	// delta'dan sahte hız TÜRETMEZ. (Eski deneme varsayılan teleport moduyla SetActorRotation çağırıp
	// dönüşü bir fizik adımında olmuş sayıyordu; bu da devasa açısal/lineer itkiye = "patlama"ya yol
	// açıyordu. Kök neden buydu, çözümü de bu.) FindBetweenNormals minimal dönüş verir: uç yöne bakar,
	// eksen etrafındaki gereksiz burulma olmaz.
	if (bAlignToThrowDirection)
	{
		const FVector ThrowDir = Direction.GetSafeNormal();
		if (!ThrowDir.IsNearlyZero())
		{
			const FVector CurrentWorldBladeAxis = Prim->GetComponentQuat().RotateVector(GetLocalBladeAxisVector());
			const FQuat DeltaQuat = FQuat::FindBetweenNormals(CurrentWorldBladeAxis, ThrowDir);
			Prim->SetWorldRotation(DeltaQuat * Prim->GetComponentQuat(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	// Kütleden bağımsız tutarlı fırlatma için yön normalize edilir ve bVelChange = true kullanılır
	Prim->AddImpulse(Direction.GetSafeNormal() * ThrowSpeed, NAME_None, true);

	if (bSpinWhileThrown)
	{
		// Dönüş ekseni ThrowDirection ile dünya Up'ının cross product'ından hesaplanır: yatay bir
		// eksen verir (hem fırlatma yönüne hem dünya Up'a dik), yani eşya kendi ekseni etrafında
		// değil, hareket düzleminde (frizbi değil, gerçek fırlatma gibi) uca/kabzaya dik tumbling yapar.
		const FVector ThrowDir = Direction.GetSafeNormal();

		FVector TumbleAxis = FVector::CrossProduct(ThrowDir, FVector::UpVector).GetSafeNormal();
		if (TumbleAxis.IsNearlyZero())
		{
			// ThrowDirection dünya Up'a (neredeyse) paralelse (dikey yukarı/aşağı fırlatma) ana
			// formül dejenere olur; bu nadir durumda BladeAxis'i, o da işe yaramazsa dünya Forward'ı
			// referans alan bir fallback kullanılır.
			const FVector WorldBladeAxis = Prim->GetComponentRotation().RotateVector(GetLocalBladeAxisVector());
			TumbleAxis = FVector::CrossProduct(ThrowDir, WorldBladeAxis).GetSafeNormal();
			if (TumbleAxis.IsNearlyZero())
			{
				TumbleAxis = FVector::CrossProduct(ThrowDir, FVector::ForwardVector).GetSafeNormal();
			}
		}

		Prim->SetPhysicsAngularVelocityInDegrees(TumbleAxis * SpinSpeedDegrees);
	}

	if (bSpawnTrailOnThrow && TrailEffect)
	{
		// Eşyaya attach edilmiş, oto-destroy açık bir Niagara instance: bStickOnHit tetiklendiğinde
		// Deactivate() çağrılınca yeni parçacık üretimi durur, var olanlar söndükten sonra
		// bAutoDestroy sayesinde component kendini otomatik temizler.
		ActiveTrailComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			TrailEffect, Prim, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true);
	}
}

void UThrowableComponent::OnOwnerHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	AActor* Owner = GetOwner();

	// Ele geçirilmişken (possession) throwable çarpma mantığı tamamen susar: hasar/kırılma/gürültü/
	// saplanma UPossessableComponent'e devredilmiştir (bkz. SetSuspended).
	if (bSuspended) return;

	// Hasar hesaplaması her zaman sunucuda; server-authoritative deseni korunur
	if (!Owner || !Owner->HasAuthority() || !OtherActor || OtherActor == Owner) return;

	// Çarpma çatırtısı gürültü motoruna gider: yaratık duyar ve gelir. Kabza/ağız ayrımı
	// yapılmaz — fiziksel temas sesi hasardan bağımsızdır. Sorumlu, fırlatan oyuncudur.
	if (ImpactNoiseLoudness > 0.f && GetWorld()->GetTimeSeconds() - LastImpactNoiseTime >= ImpactNoiseCooldown)
	{
		LastImpactNoiseTime = GetWorld()->GetTimeSeconds();
		AActor* NoiseInstigator = ThrowerController.IsValid() ? ThrowerController->GetPawn() : nullptr;
		UParanormalNoiseEmitter::EmitNoise(this, Owner, Hit.ImpactPoint, ImpactNoiseLoudness, NoiseInstigator);
	}

	const bool bIsBladeHit = !bUseDirectionalDamage || IsBladeHit(Hit);

	// Fırlatma çarpması mı, yoksa yavaş temas/dokunma mı? Çarpma anındaki eşya hızına bakılır:
	// hızlı gelen eşya fırlatılmıştır (tam hasar), yerde duran/yavaş eşyaya dokunmak temastır.
	// Bu ayrım, "eşyanın üstünden geçince hasar alma" sorununu çözer.
	const UPrimitiveComponent* Prim = GetOwnerPrimitive();
	const float HitSpeed = Prim ? Prim->GetPhysicsLinearVelocity().Size() : 0.f;
	const bool bIsThrownImpact = HitSpeed >= ThrownImpactSpeed;

#if ENABLE_DRAW_DEBUG
	if (bDebugDrawHits)
	{
		DrawDebugPoint(GetWorld(), Hit.ImpactPoint, 12.f, bIsBladeHit ? FColor::Green : FColor::Red, false, 3.f);
	}
#endif

	// Uygulanacak hasarı belirle
	float DamageToApply = 0.f;
	if (bIsThrownImpact)
	{
		// Fırlatma çarpması: mevcut bölgesel kurallar geçerli (blade = tam ThrowDamage, kabza = HandleHitDamage)
		DamageToApply = bIsBladeHit ? ThrowDamage : HandleHitDamage;
	}
	else if (bDealContactDamage && bIsBladeHit)
	{
		// Yavaş temas: yalnızca bu eşya "temas hasarı" veriyorsa VE tehlikeli (blade) bölgeye
		// değdiyse. Kabzaya/gövdeye dokunmak (şişe vb.) hasar vermez.
		DamageToApply = ContactDamage;
	}

	if (DamageToApply > 0.f)
	{
		UGameplayStatics::ApplyPointDamage(OtherActor, DamageToApply, NormalImpulse.GetSafeNormal(), Hit, ThrowerController.Get(), Owner, UDamageType::StaticClass());
	}

	// Kırılma: yeterince sert çarptıysa parçalan (hasardan bağımsız). Kırıldıysa saplanma vb. atlanır.
	if (bBreakOnImpact && !bHasBroken && HitSpeed >= BreakImpactSpeed)
	{
		BreakItem(Hit.ImpactPoint);
		return;
	}

	if (bStickOnHit && HitComponent)
	{
		// Fiziği durdurup çarpılan component'e attach ediyoruz: hareketli bir hedefe (örn. bir
		// düşman) çarparsa onunla birlikte hareket eder, sabit geometriye çarparsa olduğu yerde kalır.
		// QueryOnly (NoCollision değil): TryPickup'ın line trace'i (ECC_Visibility) hâlâ bu eşyayı
		// görüp tekrar alınabilmesini sağlıyor.
		HitComponent->SetSimulatePhysics(false);
		HitComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		if (OtherComp)
		{
			HitComponent->AttachToComponent(OtherComp, FAttachmentTransformRules::KeepWorldTransform);
		}

		// Saplandı: trail'in yeni parçacık üretmesine gerek yok. Deactivate() sonrası var olan
		// parçacıklar kendi ömürlerince söner, bAutoDestroy (spawn anında açıldı) component'i temizler.
		if (ActiveTrailComponent)
		{
			ActiveTrailComponent->Deactivate();
			ActiveTrailComponent = nullptr;
		}
	}
}

void UThrowableComponent::BreakItem(const FVector& Location)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || bHasBroken) return;

	bHasBroken = true;

	// Kırılmayı tüm makinelerde oynat (mesh gizle + OnBreak), sonra sunucuda kısa gecikmeyle yok et.
	// Gecikme, güvenilir multicast'in actor kanalı kapanmadan client'lara ulaşmasına zaman tanır.
	MulticastBreak(Location);
	Owner->SetLifeSpan(0.2f);
}

void UThrowableComponent::MulticastBreak_Implementation(FVector Location)
{
	// Tasarımcı kancası: kıymık/cam sesi/Niagara (her makinede)
	OnBreak(Location);

	// Uçuştaki iz varsa (sunucuda spawn olmuştu) durdur
	StopTrail();

	// Kırık eşya görünmez olsun + fizik/çarpışma dursun (her makinede)
	if (UPrimitiveComponent* Prim = GetOwnerPrimitive())
	{
		Prim->SetSimulatePhysics(false);
		Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Prim->SetVisibility(false, true);
	}
}

bool UThrowableComponent::IsBladeHit(const FHitResult& Hit) const
{
	const UPrimitiveComponent* Prim = GetOwnerPrimitive();
	if (!Prim) return true; // Bilgi yoksa güvenli varsayım: hasar ver

	const FVector LocalPoint = Prim->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);

	float DistanceAlongBlade = 0.f;
	switch (BladeAxis)
	{
	case EAxis::X: DistanceAlongBlade = LocalPoint.X; break;
	case EAxis::Y: DistanceAlongBlade = LocalPoint.Y; break;
	case EAxis::Z: DistanceAlongBlade = LocalPoint.Z; break;
	default: break;
	}

	// Pivot kabza ucunda olabilir (tek yönlü) veya kabzanın ortasında olabilir (iki yönlü);
	// mutlak mesafe her iki yerleşimde de doğru çalışır.
	return FMath::Abs(DistanceAlongBlade) >= HandleZoneLength;
}
