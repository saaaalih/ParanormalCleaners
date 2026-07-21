// Fill out your copyright notice in the Description page of Project Settings.


#include "MeleeComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"

UMeleeComponent::UMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	MeleeDamage = 15.f;
	SwingRange = 150.f;
	SwingCooldown = 0.6f;
	LastSwingTime = -100.f;
}

bool UMeleeComponent::CanSwing() const
{
	return GetWorld() && (GetWorld()->GetTimeSeconds() - LastSwingTime) >= SwingCooldown;
}

bool UMeleeComponent::Swing(AActor* Wielder, FVector TraceStart, FVector TraceDirection)
{
	AActor* Owner = GetOwner();

	// Hasar hesaplaması her zaman sunucuda; server-authoritative deseni korunur
	if (!Owner || !Owner->HasAuthority() || !CanSwing()) return false;

	LastSwingTime = GetWorld()->GetTimeSeconds();

	const FVector SafeDirection = TraceDirection.GetSafeNormal();
	const FVector TraceEnd = TraceStart + SafeDirection * SwingRange;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);
	if (Wielder)
	{
		QueryParams.AddIgnoredActor(Wielder);
	}

	// Tek bir kanal (eski ECC_Pawn) yalnızca yaratık/oyunculara vururdu; yıkılabilir prop, kapı,
	// yerde duran fiziksel eşyalar ıskalanıyordu. Object-type sorgusuyla hepsine vurulur:
	//   Pawn        → yaratık + oyuncular (friendly-fire komedisi)
	//   WorldDynamic → yıkılabilir prop, kapı vb.
	//   PhysicsBody  → yerde duran fiziksel eşyalar
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByObjectType(Hit, TraceStart, TraceEnd, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(30.f), QueryParams);

	if (bHit && Hit.GetActor())
	{
		// Wielder'ın controller'ı EventInstigator olarak geçilir: hasarı KİMİN verdiği bilinsin
		// (yaratık def etme ödülü coin/puan olarak bu bilgiye dayanır)
		AController* InstigatorController = nullptr;
		if (const APawn* WielderPawn = Cast<APawn>(Wielder))
		{
			InstigatorController = WielderPawn->GetController();
		}

		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), MeleeDamage, SafeDirection, Hit, InstigatorController, Owner, UDamageType::StaticClass());
		OnSwingHit(Hit.GetActor(), Hit);
	}

	return bHit;
}
