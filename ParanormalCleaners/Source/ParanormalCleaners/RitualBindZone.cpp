// Fill out your copyright notice in the Description page of Project Settings.


#include "RitualBindZone.h"
#include "InteractableItem.h"
#include "ParanormalCharacter.h"
#include "ParanormalCreature.h"
#include "ParanormalNoiseEmitter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

ARitualBindZone::ARitualBindZone()
{
	// Etkileşim event-güdümlü; per-frame tick gerekmez
	PrimaryActorTick.bCanEverTick = false;

	// Multicast FX RPC'lerinin client'lara ulaşabilmesi için şart
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMeshComp"));
	StaticMeshComp->SetupAttachment(RootComponent);
	StaticMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Yaratık tespit hacmi: Pawn'larla overlap üretir (yaratık da ACharacter -> Pawn), engellemez
	BindVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("BindVolume"));
	BindVolume->SetupAttachment(RootComponent);
	BindVolume->SetBoxExtent(FVector(150.f, 150.f, 120.f));
	BindVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BindVolume->SetCollisionObjectType(ECC_WorldDynamic);
	BindVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	BindVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	BindVolume->SetGenerateOverlapEvents(true);

	RequiredItemTag = TEXT("RitualItem");
	bConsumeItem = true;
	InteractionPromptText = FText::FromString(TEXT("Yaratigi zincirle"));

	// Ritüel adımı: zincirleme de ses çıkarır (RitualReceptacle kadar değil ama duyulur)
	BindNoiseLoudness = 3.f;

	BoundCreature = nullptr;
}

void ARitualBindZone::BeginPlay()
{
	Super::BeginPlay();
}

bool ARitualBindZone::CanInteract_Implementation() const
{
	// RitualReceptacle deseniyle tutarlı: her zaman etkileşilebilir, uygunluk OnInteract'ta elenir
	// (böylece "içeride yaratık yok" durumunda bile prompt görünür ve OnBindRejected FX'i oynar)
	return true;
}

FText ARitualBindZone::GetInteractionPrompt_Implementation() const
{
	return InteractionPromptText;
}

void ARitualBindZone::OnInteract_Implementation(AActor* InteractingActor)
{
	// Karakterin ServerInteract RPC zinciri zaten sunucudan geliyor; yine de emniyet kemeri
	if (!HasAuthority())
	{
		return;
	}

	AParanormalCharacter* Player = Cast<AParanormalCharacter>(InteractingActor);
	if (!Player || Player->IsDead())
	{
		return;
	}

	AInteractableItem* HeldItem = Player->CurrentItem;
	AParanormalCreature* Creature = FindCreatureInside();

	// Doğru eşya + bölgede zincirlenebilir bir yaratık şart; biri eksikse reddet (eşya tüketilmez)
	if (!HeldItem || !HeldItem->ActorHasTag(RequiredItemTag) || !Creature)
	{
		MulticastRejected(Player);
		return;
	}

	// --- ZİNCİRLE: süresiz stun + hareket kilidi (yalnızca ReleaseCreature veya def çözer) ---
	BoundCreature = Creature;
	Creature->ApplyStun(0.f);

	// Eşya tüketimi opsiyonel: bazı zincirleme itemleri tek kullanımlık, bazıları elde kalır
	if (bConsumeItem)
	{
		Player->CurrentItem = nullptr;
		HeldItem->Destroy();
	}

	UParanormalNoiseEmitter::EmitNoise(this, this, GetActorLocation(), BindNoiseLoudness, Player);

	MulticastBound(Creature, Player);
}

void ARitualBindZone::ReleaseCreature()
{
	if (!HasAuthority() || !BoundCreature)
	{
		return;
	}

	AParanormalCreature* Released = BoundCreature;
	BoundCreature = nullptr;

	// Def edilmiş yaratığın stun'ını çözmeye çalışma (EndStun zaten IsBanished'i tolere eder ama netlik için)
	if (!Released->IsBanished())
	{
		Released->EndStun();
	}

	MulticastReleased(Released);
}

AParanormalCreature* ARitualBindZone::FindCreatureInside() const
{
	if (!BindVolume)
	{
		return nullptr;
	}

	TArray<AActor*> Overlapping;
	BindVolume->GetOverlappingActors(Overlapping, AParanormalCreature::StaticClass());

	for (AActor* Actor : Overlapping)
	{
		AParanormalCreature* Creature = Cast<AParanormalCreature>(Actor);
		if (Creature && !Creature->IsBanished())
		{
			return Creature;
		}
	}

	return nullptr;
}

void ARitualBindZone::MulticastBound_Implementation(AParanormalCreature* Creature, AParanormalCharacter* ByPlayer)
{
	OnCreatureBound(Creature, ByPlayer);
}

void ARitualBindZone::MulticastRejected_Implementation(AParanormalCharacter* ByPlayer)
{
	OnBindRejected(ByPlayer);
}

void ARitualBindZone::MulticastReleased_Implementation(AParanormalCreature* Creature)
{
	OnCreatureReleased(Creature);
}
