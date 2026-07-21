// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalGameMode.h"
#include "ParanormalGameState.h"
#include "ParanormalPlayerState.h"
#include "ParanormalCharacter.h"
#include "DamageLedgerComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

AParanormalGameMode::AParanormalGameMode()
{
	// Framework sınıflarımızı bağla. DefaultPawnClass bilinçli olarak BURADA ATANMAZ:
	// karakter Blueprint'i (mesh/input asset'leriyle) BP GameMode'da seçili kalmaya devam eder.
	GameStateClass = AParanormalGameState::StaticClass();
	PlayerStateClass = AParanormalPlayerState::StaticClass();

	// Bölüm muhasebesi (kırılan eşya + dost ateşi -> bölüm sonu faturası)
	DamageLedger = CreateDefaultSubobject<UDamageLedgerComponent>(TEXT("DamageLedger"));

	RespawnDelay = 5.f;
	bAllowRespawn = true;
}

void AParanormalGameMode::HandlePlayerDeath(AController* DeadController)
{
	if (!DeadController)
	{
		return;
	}

	if (bAllowRespawn)
	{
		// Controller'ı lambda ile zayıf yakala: respawn beklerken oyuncu oyundan çıkarsa
		// timer boşa düşer, dangling pointer'a erişilmez
		FTimerHandle RespawnTimerHandle;
		TWeakObjectPtr<AController> WeakController(DeadController);

		GetWorldTimerManager().SetTimer(RespawnTimerHandle, [this, WeakController]()
		{
			if (WeakController.IsValid())
			{
				RespawnPlayer(WeakController.Get());
			}
		}, RespawnDelay, false);
	}
	else if (!IsAnyPlayerAlive())
	{
		// Respawn kapalı ve yaşayan kalmadı: bölüm başarısız
		if (AParanormalGameState* PGS = GetGameState<AParanormalGameState>())
		{
			PGS->SetMissionPhase(EMissionPhase::Failed);
		}
	}
}

void AParanormalGameMode::RespawnPlayer(AController* Controller)
{
	if (!Controller)
	{
		return;
	}

	// Ölen pawn Die() içinde controller'dan ayrıldı (DetachFromControllerPendingDestroy);
	// RestartPlayer PlayerStart'tan yeni bir pawn spawn edip possess eder
	RestartPlayer(Controller);
}

bool AParanormalGameMode::IsAnyPlayerAlive() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		const AParanormalCharacter* Character = Cast<AParanormalCharacter>(PC->GetPawn());
		if (Character && !Character->IsDead())
		{
			return true;
		}
	}

	return false;
}
