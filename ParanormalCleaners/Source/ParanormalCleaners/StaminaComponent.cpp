// Fill out your copyright notice in the Description page of Project Settings.


#include "StaminaComponent.h"
#include "Net/UnrealNetwork.h"

UStaminaComponent::UStaminaComponent()
{
	// Harcama/dolum zamana bağlı süreçler — tick şart. Ama YALNIZCA sunucuda çalışır
	// (BeginPlay'de client tick'i kapatılır); client'lar replike değeri tüketir.
	PrimaryComponentTick.bCanEverTick = true;

	// UPROPERTY'lerimizin (Stamina/bExhausted) replicate olabilmesi için şart
	SetIsReplicatedByDefault(true);

	MaxStamina = 100.f;
	Stamina = MaxStamina;
	bExhausted = false;

	SprintDrainPerSecond = 18.f;
	RegenPerSecond = 14.f;
	RegenDelay = 1.2f;
	MinStaminaToSprint = 20.f;

	bDraining = false;
	LastDrainTime = -100.f;
}

void UStaminaComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UStaminaComponent, Stamina);
	DOREPLIFETIME(UStaminaComponent, bExhausted);
}

void UStaminaComponent::BeginPlay()
{
	Super::BeginPlay();

	// Enerji otoritesi sunucuda; client'ta simülasyon tick'i boşuna dönmesin
	if (GetOwnerRole() == ROLE_Authority)
	{
		Stamina = MaxStamina;
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

void UStaminaComponent::SetDraining(bool bNewDraining)
{
	// Yalnızca sunucu anlamlandırır (karakter de yalnızca sunucu Tick'inden çağırır)
	if (GetOwnerRole() == ROLE_Authority)
	{
		bDraining = bNewDraining;
	}
}

void UStaminaComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float OldStamina = Stamina;
	const float Now = GetWorld()->GetTimeSeconds();

	if (bDraining && Stamina > 0.f)
	{
		Stamina = FMath::Max(Stamina - SprintDrainPerSecond * DeltaTime, 0.f);
		LastDrainTime = Now;
	}
	else if (!bDraining && Stamina < MaxStamina && Now - LastDrainTime >= RegenDelay)
	{
		Stamina = FMath::Min(Stamina + RegenPerSecond * DeltaTime, MaxStamina);
	}

	if (Stamina == OldStamina)
	{
		return; // değer oynamadıysa event de yok — UI'a gereksiz dokunuş olmaz
	}

	// Histerezis: 0'da kilitle (tükenme politikasını sahibi uygular), tabanda aç
	if (!bExhausted && Stamina <= 0.f)
	{
		bExhausted = true;
		OnStaminaDepleted.Broadcast(this);
	}
	else if (bExhausted && Stamina >= MinStaminaToSprint)
	{
		bExhausted = false;
	}

	// Sunucuda RepNotify otomatik tetiklenmez: UI event'ini elle yayınla
	// (listen-server host'un kendi barı da bununla akar)
	OnStaminaChanged.Broadcast(this, Stamina, MaxStamina);
}

void UStaminaComponent::OnRep_Stamina()
{
	OnStaminaChanged.Broadcast(this, Stamina, MaxStamina);
}

void UStaminaComponent::OnRep_Exhausted()
{
	// Kilit durumu tek başına da değişebilir (ör. tabana dolum anı) — UI'ın
	// "kilitli/açık" rengini tazelemesi için aynı event kanalını kullan
	OnStaminaChanged.Broadcast(this, Stamina, MaxStamina);
}
