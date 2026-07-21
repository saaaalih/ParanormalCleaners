// Fill out your copyright notice in the Description page of Project Settings.


#include "HealthComponent.h"
#include "Net/UnrealNetwork.h"

UHealthComponent::UHealthComponent()
{
	// Hasar event-güdümlü akar; per-frame tick gerekmez
	PrimaryComponentTick.bCanEverTick = false;

	// UPROPERTY'lerimizin (Health/bIsDead) replicate olabilmesi için şart
	SetIsReplicatedByDefault(true);

	MaxHealth = 100.f;
	Health = MaxHealth;
	bIsDead = false;
}

void UHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UHealthComponent, Health);
	DOREPLIFETIME(UHealthComponent, bIsDead);
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Can ve hasar otoritesi sunucuda; client sadece replike değerleri alır
	if (GetOwnerRole() == ROLE_Authority)
	{
		Health = MaxHealth;

		if (AActor* Owner = GetOwner())
		{
			Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleTakeAnyDamage);
		}
	}
}

void UHealthComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (bIsDead || Damage <= 0.f)
	{
		return;
	}

	Health = FMath::Clamp(Health - Damage, 0.f, MaxHealth);

	// Sunucuda RepNotify otomatik tetiklenmez: UI ve oynanış event'lerini elle yayınla
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
	OnDamaged.Broadcast(this, Damage, InstigatedBy, DamageCauser);

	if (Health <= 0.f)
	{
		bIsDead = true;
		OnDeath.Broadcast(this, InstigatedBy);
	}
}

void UHealthComponent::Heal(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority || bIsDead || Amount <= 0.f)
	{
		return;
	}

	Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
}

void UHealthComponent::Kill(AController* Instigator)
{
	// Hasar akışını atlar ama SONUCU (ölüm) aynıdır: OnDeath tüm dinleyicilere (yaratığın
	// HandleBanish'i: ödül + GameState bildirimi + AI durdurma + ragdoll) normal yoldan ulaşır.
	if (GetOwnerRole() != ROLE_Authority || bIsDead)
	{
		return;
	}

	Health = 0.f;
	bIsDead = true;

	// Sunucuda RepNotify otomatik tetiklenmez: UI + ölüm zincirini elle yayınla
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
	OnDeath.Broadcast(this, Instigator);
}

void UHealthComponent::OnRep_Health()
{
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
}

void UHealthComponent::OnRep_IsDead()
{
	if (bIsDead)
	{
		// Client tarafı: ölüm görsellerini tetiklemek için. Instigator client'ta bilinmeyebilir (null).
		OnDeath.Broadcast(this, nullptr);
	}
}
