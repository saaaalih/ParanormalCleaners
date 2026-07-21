// Fill out your copyright notice in the Description page of Project Settings.


#include "DamageLedgerComponent.h"
#include "ParanormalCharacter.h"
#include "ParanormalPlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"

UDamageLedgerComponent::UDamageLedgerComponent()
{
	// Muhasebe event-güdümlü akar; per-frame tick gerekmez
	PrimaryComponentTick.bCanEverTick = false;

	MissionRewardPool = 1000;
	FriendlyFireCoinPerDamage = 1.f;
	bFinalized = false;
}

void UDamageLedgerComponent::BeginPlay()
{
	Super::BeginPlay();

	// GameMode zaten yalnızca sunucuda var olur; yine de emniyet kemeri
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	// Merkezi olay kanalına abone ol (GameState, GameMode'dan önce spawn edilir — BeginPlay'de hazırdır)
	if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
	{
		GS->OnPropDestroyed.AddDynamic(this, &UDamageLedgerComponent::HandlePropDestroyed);
		GS->OnFriendlyFire.AddDynamic(this, &UDamageLedgerComponent::HandleFriendlyFire);
		GS->OnMissionPhaseChangedEvent.AddDynamic(this, &UDamageLedgerComponent::HandleMissionPhaseChanged);
	}
}

void UDamageLedgerComponent::HandlePropDestroyed(const FString& PropName, int32 PenaltyCost, AController* ResponsibleInstigator)
{
	if (bFinalized)
	{
		return;
	}

	FDamageLedgerEntry Entry;
	Entry.EntryType = EDamageLedgerEntryType::PropDestroyed;
	Entry.Description = PropName;
	Entry.PenaltyCost = FMath::Max(0, PenaltyCost);
	Entry.ResponsiblePlayer = ResolvePlayerState(ResponsibleInstigator);

	Entries.Add(Entry);
}

void UDamageLedgerComponent::HandleFriendlyFire(AParanormalCharacter* Victim, AController* InstigatorController, float Damage)
{
	if (bFinalized || Damage <= 0.f)
	{
		return;
	}

	FDamageLedgerEntry Entry;
	Entry.EntryType = EDamageLedgerEntryType::FriendlyFire;
	Entry.PenaltyCost = FMath::CeilToInt(Damage * FriendlyFireCoinPerDamage);
	Entry.ResponsiblePlayer = ResolvePlayerState(InstigatorController);
	Entry.Damage = Damage;

	// Fatura satırı için okunur özet ("Salih -> Ahmet: 25 hasar")
	const FString VictimName = (Victim && Victim->GetPlayerState()) ? Victim->GetPlayerState()->GetPlayerName() : TEXT("?");
	const FString AttackerName = Entry.ResponsiblePlayer ? Entry.ResponsiblePlayer->GetPlayerName() : TEXT("?");
	Entry.Description = FString::Printf(TEXT("%s -> %s"), *AttackerName, *VictimName);

	Entries.Add(Entry);
}

void UDamageLedgerComponent::HandleMissionPhaseChanged(EMissionPhase NewPhase, EMissionPhase OldPhase)
{
	// Bölüm bitti: faturayı kes. Ödeme yalnızca başarıda dağıtılır (batan görevden maaş çıkmaz,
	// ama fatura yine de gösterilir — komedi motoru "kim batırdı" ekranını hak ediyor)
	if (NewPhase == EMissionPhase::Completed)
	{
		FinalizeBill(true);
	}
	else if (NewPhase == EMissionPhase::Failed)
	{
		FinalizeBill(false);
	}
}

APlayerState* UDamageLedgerComponent::ResolvePlayerState(AController* Controller) const
{
	// Yaratığın AI controller'ında PlayerState yoktur -> null döner, kalem "Bilinmeyen"e yazılır
	return Controller ? Controller->PlayerState : nullptr;
}

int32 UDamageLedgerComponent::GetTotalPenalty() const
{
	int32 Total = 0;
	for (const FDamageLedgerEntry& Entry : Entries)
	{
		Total += Entry.PenaltyCost;
	}
	return Total;
}

void UDamageLedgerComponent::FinalizeBill(bool bGrantPayout)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || bFinalized)
	{
		return;
	}

	bFinalized = true;

	AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>();
	if (!GS)
	{
		return;
	}

	// --- Oyuncu bazında topla ---
	// Anahtar null olabilir (sorumsuz/yaratık kaynaklı yıkım) — "Bilinmeyen" satırına gider
	TMap<APlayerState*, FPlayerBillEntry> PerPlayer;

	for (const FDamageLedgerEntry& Entry : Entries)
	{
		FPlayerBillEntry& Bill = PerPlayer.FindOrAdd(Entry.ResponsiblePlayer);
		Bill.TotalPenalty += Entry.PenaltyCost;

		if (Entry.EntryType == EDamageLedgerEntryType::PropDestroyed)
		{
			Bill.PropsBroken++;
		}
		else if (Entry.EntryType == EDamageLedgerEntryType::FriendlyFire)
		{
			Bill.FriendlyFireDamage += Entry.Damage;
		}
	}

	FMissionBill FinalBill;
	FinalBill.RewardPool = MissionRewardPool;

	int32 TotalPenalty = 0;
	for (TPair<APlayerState*, FPlayerBillEntry>& Pair : PerPlayer)
	{
		Pair.Value.PlayerName = Pair.Key ? Pair.Key->GetPlayerName() : TEXT("Bilinmeyen");
		TotalPenalty += Pair.Value.TotalPenalty;
		FinalBill.Entries.Add(Pair.Value);
	}

	// En suçlu en üstte (fatura ekranının yıldızı)
	FinalBill.Entries.Sort([](const FPlayerBillEntry& A, const FPlayerBillEntry& B)
	{
		return A.TotalPenalty > B.TotalPenalty;
	});

	FinalBill.NetPayout = FMath::Max(0, MissionRewardPool - TotalPenalty);

	// --- Ödeme dağıtımı (yalnızca başarılı görevde) ---
	// Net ödeme, bölümdeki oyunculara eşit bölünür; def etme ödülü (BanishCoinReward) bundan
	// bağımsız olarak zaten anında verilmişti.
	if (bGrantPayout && FinalBill.NetPayout > 0 && GS->PlayerArray.Num() > 0)
	{
		const int32 SharePerPlayer = FinalBill.NetPayout / GS->PlayerArray.Num();
		if (SharePerPlayer > 0)
		{
			for (APlayerState* PS : GS->PlayerArray)
			{
				if (AParanormalPlayerState* PPS = Cast<AParanormalPlayerState>(PS))
				{
					PPS->AddCoins(SharePerPlayer);
				}
			}
		}
	}

	// Faturayı herkese yayınla (GameState replike eder, UI OnFinalBillReady ile uyanır)
	GS->SetFinalBill(FinalBill);
}
