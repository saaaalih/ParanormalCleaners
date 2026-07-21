// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalGameState.h"
#include "MissionManagerComponent.h"
#include "Net/UnrealNetwork.h"

AParanormalGameState::AParanormalGameState()
{
	MissionPhase = EMissionPhase::Preparing;

	// Görev yöneticisi herkese ortak durum taşıdığı için GameState'in default subobject'i;
	// kendi Objectives dizisini kendi replike eder (bkz. UMissionManagerComponent)
	MissionManager = CreateDefaultSubobject<UMissionManagerComponent>(TEXT("MissionManager"));
}

void AParanormalGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AParanormalGameState, MissionPhase);
	DOREPLIFETIME(AParanormalGameState, FinalBill);
}

void AParanormalGameState::SetMissionPhase(EMissionPhase NewPhase)
{
	if (!HasAuthority() || MissionPhase == NewPhase)
	{
		return;
	}

	const EMissionPhase OldPhase = MissionPhase;
	MissionPhase = NewPhase;

	// Sunucu (listen server dahil) OnRep almaz; event'leri manuel tetikle
	OnMissionPhaseChanged(NewPhase, OldPhase);
	OnMissionPhaseChangedEvent.Broadcast(NewPhase, OldPhase);
}

void AParanormalGameState::OnRep_MissionPhase(EMissionPhase OldPhase)
{
	OnMissionPhaseChanged(MissionPhase, OldPhase);
	OnMissionPhaseChangedEvent.Broadcast(MissionPhase, OldPhase);
}

void AParanormalGameState::SetFinalBill(const FMissionBill& Bill)
{
	if (!HasAuthority())
	{
		return;
	}

	FinalBill = Bill;
	FinalBill.bIsReady = true;

	// Sunucu (listen host) OnRep almaz; UI kancasını elle tetikle
	OnFinalBillReady();
}

void AParanormalGameState::OnRep_FinalBill()
{
	// İlk replikasyonda boş/hazırlıksız değer gelebilir; UI yalnızca gerçek faturayla uyandırılır
	if (FinalBill.bIsReady)
	{
		OnFinalBillReady();
	}
}

void AParanormalGameState::NotifyCreatureBanished(AParanormalCreature* Creature, AController* Banisher)
{
	if (!HasAuthority())
	{
		return;
	}

	OnCreatureBanished.Broadcast(Creature, Banisher);
}

void AParanormalGameState::NotifyPlayerDied(AParanormalCharacter* Player)
{
	if (!HasAuthority())
	{
		return;
	}

	OnPlayerDied.Broadcast(Player);
}

void AParanormalGameState::NotifyPropDestroyed(const FString& PropName, int32 PenaltyCost, AController* ResponsibleInstigator)
{
	if (!HasAuthority())
	{
		return;
	}

	OnPropDestroyed.Broadcast(PropName, PenaltyCost, ResponsibleInstigator);
}

void AParanormalGameState::NotifyFriendlyFire(AParanormalCharacter* Victim, AController* InstigatorController, float Damage)
{
	if (!HasAuthority())
	{
		return;
	}

	OnFriendlyFire.Broadcast(Victim, InstigatorController, Damage);
}
