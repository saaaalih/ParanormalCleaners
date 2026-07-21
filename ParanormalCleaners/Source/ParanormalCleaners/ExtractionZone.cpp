// Fill out your copyright notice in the Description page of Project Settings.


#include "ExtractionZone.h"
#include "ParanormalCharacter.h"
#include "ParanormalGameState.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

AExtractionZone::AExtractionZone()
{
	// Etkileşim overlap-güdümlü; per-frame tick gerekmez
	PrimaryActorTick.bCanEverTick = false;

	// Multicast BP kancalarının client'lara ulaşabilmesi için şart
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// Araç görseli: sadece kozmetik, collision'sız (oyuncu içine girip binebilsin)
	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComp"));
	MeshComp->SetupAttachment(RootComponent);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Tespit hacmi: yalnızca Pawn'larla overlap üretir, hiçbir şeyi engellemez
	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	TriggerVolume->SetupAttachment(RootComponent);
	TriggerVolume->SetBoxExtent(FVector(250.f, 250.f, 120.f));
	TriggerVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerVolume->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerVolume->SetGenerateOverlapEvents(true);

	bStartsMissionOnDisembark = true;
	bCompletesMissionOnBoard = true;
	bAnyoneEverBoarded = false;
}

void AExtractionZone::BeginPlay()
{
	Super::BeginPlay();

	// Overlap yalnızca sunucuda dinlenir: faz kararları sunucu-yetkilidir
	if (HasAuthority() && TriggerVolume)
	{
		TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &AExtractionZone::OnTriggerBeginOverlap);
		TriggerVolume->OnComponentEndOverlap.AddDynamic(this, &AExtractionZone::OnTriggerEndOverlap);
	}
}

void AExtractionZone::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		return;
	}

	AParanormalCharacter* Char = Cast<AParanormalCharacter>(OtherActor);
	if (!Char || Char->IsDead() || PlayersInside.Contains(Char))
	{
		return;
	}

	PlayersInside.Add(Char);
	bAnyoneEverBoarded = true;

	MulticastBoardChanged(Char, true);
	EvaluatePhaseTransition();
}

void AExtractionZone::OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	AParanormalCharacter* Char = Cast<AParanormalCharacter>(OtherActor);
	if (!Char || !PlayersInside.Contains(Char))
	{
		return;
	}

	PlayersInside.Remove(Char);

	MulticastBoardChanged(Char, false);
	EvaluatePhaseTransition();
}

void AExtractionZone::EvaluatePhaseTransition()
{
	if (!HasAuthority())
	{
		return;
	}

	AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>();
	if (!GS)
	{
		return;
	}

	// GİRİŞ: Preparing fazında, biri bir kez bindikten sonra herkes indiyse -> görev başlar
	if (bStartsMissionOnDisembark && GS->MissionPhase == EMissionPhase::Preparing)
	{
		if (bAnyoneEverBoarded && PlayersInside.Num() == 0)
		{
			MulticastMissionMoment(false);
			GS->SetMissionPhase(EMissionPhase::InProgress);
		}
		return;
	}

	// ÇIKIŞ: Extraction fazında tüm yaşayan oyuncular bindiyse -> görev tamamlanır.
	// Faz kilidi bilinçli: erkenden binmek görevi bitiremez (ancak ritüel Extraction'ı açtıysa).
	if (bCompletesMissionOnBoard && GS->MissionPhase == EMissionPhase::Extraction)
	{
		if (AreAllLivingPlayersInside())
		{
			MulticastMissionMoment(true);
			GS->SetMissionPhase(EMissionPhase::Completed);
		}
	}
}

bool AExtractionZone::AreAllLivingPlayersInside() const
{
	int32 LivingCount = 0;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		AParanormalCharacter* Char = Cast<AParanormalCharacter>(PC->GetPawn());
		if (!Char || Char->IsDead())
		{
			continue;
		}

		++LivingCount;

		// Yaşayan bir oyuncu hâlâ dışarıdaysa henüz hazır değiliz
		if (!PlayersInside.Contains(Char))
		{
			return false;
		}
	}

	// Kimse yoksa "hepsi bindi" sayılmaz (boş sahnede görev kendiliğinden bitmesin)
	return LivingCount > 0;
}

void AExtractionZone::MulticastBoardChanged_Implementation(AParanormalCharacter* Player, bool bBoarded)
{
	if (bBoarded)
	{
		OnPlayerBoarded(Player);
	}
	else
	{
		OnPlayerDisembarked(Player);
	}
}

void AExtractionZone::MulticastMissionMoment_Implementation(bool bAllAboard)
{
	if (bAllAboard)
	{
		OnAllPlayersAboard();
	}
	else
	{
		OnMissionDeparture();
	}
}
