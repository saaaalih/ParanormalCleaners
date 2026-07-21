// Fill out your copyright notice in the Description page of Project Settings.


#include "DestructibleProp.h"
#include "HealthComponent.h"
#include "ParanormalGameState.h"
#include "ParanormalNoiseEmitter.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Controller.h"

// Sets default values
ADestructibleProp::ADestructibleProp()
{
	// Hasar event-güdümlü (HealthComp) akar; per-frame tick gerekmez
	PrimaryActorTick.bCanEverTick = false;

	// Enable Replication
	bReplicates = true;

	// Create and setup StaticMeshComponent as Root
	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMeshComp"));
	RootComponent = StaticMeshComp;
	StaticMeshComp->SetIsReplicated(true);

	// Can/hasar ortak component'te (oyuncu/yaratıkla aynı sistem). MaxHealth: Components > HealthComp.
	HealthComp = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComp"));

	PenaltyCost = 50;
	DestructionNoiseLoudness = 2.f;
}

// Called when the game starts or when spawned
void ADestructibleProp::BeginPlay()
{
	Super::BeginPlay();

	if (HealthComp)
	{
		HealthComp->OnHealthChanged.AddDynamic(this, &ADestructibleProp::HandleHealthChanged);
		HealthComp->OnDeath.AddDynamic(this, &ADestructibleProp::HandleDestroyed);
	}
}

void ADestructibleProp::HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue)
{
	// C++ delegate'ini BP kancasına köprüle (mevcut kırılma efekti Blueprint'i değişmeden çalışır)
	OnHealthChanged(NewHealth, MaxHealthValue);
}

void ADestructibleProp::HandleDestroyed(UHealthComponent* HC, AController* LastInstigator)
{
	// Yalnızca sunucuda, actor yok edilmeden ÖNCE: fatura kaydı + kırılma gürültüsü
	if (HasAuthority())
	{
		// Merkezi olay kanalına bildir; hasar defteri (UDamageLedgerComponent) oradan dinler.
		// LastInstigator hasar zincirinden gelir (Throwable/Melee EventInstigator doldurur).
		if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
		{
			GS->NotifyPropDestroyed(PropDisplayName.IsEmpty() ? GetName() : PropDisplayName, PenaltyCost, LastInstigator);
		}

		// Kırılma sesi yaratığın kulağına gider: sorumlusu kırılmaya sebep olan oyuncudur
		AActor* NoiseInstigator = LastInstigator ? LastInstigator->GetPawn() : nullptr;
		UParanormalNoiseEmitter::EmitNoise(this, this, GetActorLocation(), DestructionNoiseLoudness, NoiseInstigator);
	}

	OnDestroyedProp();
}

void ADestructibleProp::OnDestroyedProp()
{
	// Yıkım mantığı (kırılma parçacıkları/ses BP'de OnHealthChanged veya bir alt sınıf kancasından),
	// ardından sunucuda actor'ı yok et
	if (HasAuthority())
	{
		Destroy();
	}
}

bool ADestructibleProp::CanInteract_Implementation() const
{
	return false;
}
