// Fill out your copyright notice in the Description page of Project Settings.


#include "RitualReceptacle.h"
#include "InteractableItem.h"
#include "ParanormalCharacter.h"
#include "ParanormalGameState.h"
#include "MissionManagerComponent.h"
#include "ParanormalNoiseEmitter.h"
#include "Components/StaticMeshComponent.h"

ARitualReceptacle::ARitualReceptacle()
{
	// Etkileşim event-güdümlü; per-frame tick gerekmez
	PrimaryActorTick.bCanEverTick = false;

	// Multicast FX RPC'lerinin client'lara ulaşabilmesi için şart
	bReplicates = true;

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMeshComp"));
	RootComponent = StaticMeshComp;

	RequiredItemTag = TEXT("RitualItem");
	ObjectiveID = TEXT("BurnCursedItems");
	ObjectiveDisplayText = FText::FromString(TEXT("Lanetli Esyalari Yak"));
	ObjectiveTargetCount = 3;
	bIsRitualObjective = true;
	InteractionPromptText = FText::FromString(TEXT("Rituel esyasini yerlestir"));

	// 5.0 = dinleyicinin işitme menzilini 5'e katlar — "tüm ev duydu" (bkz. UParanormalNoiseEmitter)
	AcceptNoiseLoudness = 5.f;
}

void ARitualReceptacle::BeginPlay()
{
	Super::BeginPlay();

	// Görev hedefini kendiliğinden kaydet: sahneye kazan koymak "Yak: 0/3" hedefini yaratmaya
	// yeter, tasarımcının ayrıca görev listesi doldurması gerekmez (EnsureObjective idempotent —
	// aynı ID'li ikinci yuva hedefi çoğaltmaz)
	if (HasAuthority())
	{
		if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
		{
			if (UMissionManagerComponent* MM = GS->GetMissionManager())
			{
				MM->EnsureObjective(ObjectiveID, ObjectiveDisplayText, ObjectiveTargetCount, bIsRitualObjective, PrerequisiteObjectiveID);
			}
		}
	}
}

bool ARitualReceptacle::CanInteract_Implementation() const
{
	return true;
}

FText ARitualReceptacle::GetInteractionPrompt_Implementation() const
{
	return InteractionPromptText;
}

void ARitualReceptacle::OnInteract_Implementation(AActor* InteractingActor)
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

	// Eşyasız veya yanlış eşyayla gelindi: reddet (BP "olmaz" efekti oynatır)
	if (!HeldItem || !HeldItem->ActorHasTag(RequiredItemTag))
	{
		MulticastItemRejected(Player);
		return;
	}

	// Görev yöneticisini bir kez çöz: hem önkoşul kapısı hem ilerleme kaydı buradan akar
	UMissionManagerComponent* MM = nullptr;
	if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
	{
		MM = GS->GetMissionManager();
	}

	// Önkoşul/dolu kapısı: yuva şu an ilerleme kabul edemiyorsa (önceki adım bitmemiş veya hedef
	// zaten dolu) eşyayı TÜKETME, reddet — oyuncunun ritüel eşyası boşa gitmesin.
	if (MM && !MM->CanRegisterProgress(ObjectiveID))
	{
		MulticastItemRejected(Player);
		return;
	}

	// --- KABUL: eşyayı elden al ve dünyadan yok et ---
	// CurrentItem replike olduğu için el, tüm client'larda boşalır; Destroy da replike edilir
	Player->CurrentItem = nullptr;
	HeldItem->Destroy();

	// --- DEVASA gürültü: ritüel adımı yaratığı ayağına çağırır (tasarım gereği risklidir) ---
	UParanormalNoiseEmitter::EmitNoise(this, this, GetActorLocation(), AcceptNoiseLoudness, Player);

	// --- Görev ilerlemesi: 3/3'te MissionManager yaratığı zayıflatıp faza geçer ---
	if (MM)
	{
		MM->RegisterObjectiveProgress(ObjectiveID, 1);
	}

	// VFX/ses her makinede
	MulticastItemAccepted(Player);
}

void ARitualReceptacle::MulticastItemAccepted_Implementation(AParanormalCharacter* ByPlayer)
{
	OnRitualItemAccepted(ByPlayer);
}

void ARitualReceptacle::MulticastItemRejected_Implementation(AParanormalCharacter* ByPlayer)
{
	OnRitualItemRejected(ByPlayer);
}
