// Fill out your copyright notice in the Description page of Project Settings.


#include "MissionManagerComponent.h"
#include "ParanormalGameState.h"
#include "ParanormalCreature.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

UMissionManagerComponent::UMissionManagerComponent()
{
	// Görev akışı event-güdümlü (RegisterObjectiveProgress); per-frame tick gerekmez
	PrimaryComponentTick.bCanEverTick = false;

	// Objectives dizisinin replike olabilmesi için şart
	SetIsReplicatedByDefault(true);
}

void UMissionManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UMissionManagerComponent, Objectives);
}

void UMissionManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	// Öntanımlı hedefleri yükle (yalnızca sunucu; EnsureObjective zaten yetki kontrolü yapar)
	for (const FMissionObjective& Initial : InitialObjectives)
	{
		EnsureObjective(Initial.ObjectiveID, Initial.DisplayText, Initial.TargetCount, Initial.bIsRitualObjective, Initial.PrerequisiteObjectiveID);
	}
}

void UMissionManagerComponent::EnsureObjective(FName ObjectiveID, FText DisplayText, int32 TargetCount, bool bIsRitualObjective, FName PrerequisiteObjectiveID)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || ObjectiveID.IsNone())
	{
		return;
	}

	// İdempotent: aynı ID ikinci kez eklenmez (3 lanetli eşya da aynı kazan hedefini paylaşır)
	for (const FMissionObjective& Existing : Objectives)
	{
		if (Existing.ObjectiveID == ObjectiveID)
		{
			return;
		}
	}

	FMissionObjective NewObjective;
	NewObjective.ObjectiveID = ObjectiveID;
	NewObjective.DisplayText = DisplayText;
	NewObjective.TargetCount = FMath::Max(1, TargetCount);
	NewObjective.bIsRitualObjective = bIsRitualObjective;
	NewObjective.PrerequisiteObjectiveID = PrerequisiteObjectiveID;

	Objectives.Add(NewObjective);

	// Sunucu (listen host dahil) OnRep almaz; event'i elle yayınla
	OnObjectiveUpdated.Broadcast(NewObjective);
}

void UMissionManagerComponent::RegisterObjectiveProgress(FName ObjectiveID, int32 Amount)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Amount <= 0)
	{
		return;
	}

	for (FMissionObjective& Objective : Objectives)
	{
		if (Objective.ObjectiveID != ObjectiveID || Objective.bCompleted)
		{
			continue;
		}

		// Önkoşul tamamlanmadan ilerleme kaydedilmez (sıralı zincir güvenliği; yuva zaten
		// CanRegisterProgress ile ön eliyor ama savunma katmanı burada da tekrarlanır)
		if (!Objective.PrerequisiteObjectiveID.IsNone() && !IsObjectiveCompleted(Objective.PrerequisiteObjectiveID))
		{
			return;
		}

		Objective.CurrentCount = FMath::Min(Objective.CurrentCount + Amount, Objective.TargetCount);

		if (Objective.CurrentCount >= Objective.TargetCount)
		{
			Objective.bCompleted = true;
		}

		OnObjectiveUpdated.Broadcast(Objective);

		if (Objective.bCompleted)
		{
			HandleObjectiveCompleted(Objective);
		}

		return;
	}
}

bool UMissionManagerComponent::IsObjectiveCompleted(FName ObjectiveID) const
{
	for (const FMissionObjective& Objective : Objectives)
	{
		if (Objective.ObjectiveID == ObjectiveID)
		{
			return Objective.bCompleted;
		}
	}

	// Böyle bir hedef yok: bir önkoşul buysa "henüz tamam değil" güvenli varsayımı
	return false;
}

bool UMissionManagerComponent::CanRegisterProgress(FName ObjectiveID) const
{
	for (const FMissionObjective& Objective : Objectives)
	{
		if (Objective.ObjectiveID != ObjectiveID)
		{
			continue;
		}

		// Zaten dolu hedef daha fazla kabul etmez
		if (Objective.bCompleted)
		{
			return false;
		}

		// Önkoşul varsa tamamlanmış olmalı (None = önkoşul yok, serbest)
		return Objective.PrerequisiteObjectiveID.IsNone() || IsObjectiveCompleted(Objective.PrerequisiteObjectiveID);
	}

	// Böyle bir hedef yok
	return false;
}

bool UMissionManagerComponent::AreAllObjectivesCompleted() const
{
	if (Objectives.Num() == 0)
	{
		return false;
	}

	for (const FMissionObjective& Objective : Objectives)
	{
		if (!Objective.bCompleted)
		{
			return false;
		}
	}

	return true;
}

void UMissionManagerComponent::HandleObjectiveCompleted(const FMissionObjective& Objective)
{
	// Ritüel hedefi tamamlandı: tasarım direği "ritüel = akıllı çözüm" burada somutlaşır
	if (!Objective.bIsRitualObjective)
	{
		return;
	}

	// 1) Sahnedeki tüm (henüz def edilmemiş) yaratıklar zayıflar — artık dövülebilirler.
	// SetCreatureState zaten sunucu-yetkili ve Banished'ten geçişi reddeder.
	for (TActorIterator<AParanormalCreature> It(GetWorld()); It; ++It)
	{
		It->SetCreatureState(ECreatureState::Weakened);
	}

	// 2) Görev fazı Extraction'a geçer (replike; UI/müzik BP kancasından tepki verir)
	if (AParanormalGameState* GS = Cast<AParanormalGameState>(GetOwner()))
	{
		GS->SetMissionPhase(EMissionPhase::Extraction);
	}
}

void UMissionManagerComponent::OnRep_Objectives()
{
	// Delta bilgisi yok; UI tam liste tazelesin diye her hedef yeniden yayınlanır
	for (const FMissionObjective& Objective : Objectives)
	{
		OnObjectiveUpdated.Broadcast(Objective);
	}
}
