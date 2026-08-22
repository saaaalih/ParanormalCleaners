// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalGameMode.h"
#include "ParanormalGameState.h"
#include "ParanormalPlayerState.h"
#include "ParanormalCharacter.h"
#include "DamageLedgerComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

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

	// İstenen akış: öl -> ana menü (bkz. header'daki uyarı)
	bReturnToMenuOnDeath = true;
	MenuLevelName = TEXT("Lvl_MainMenu");
	ReturnToMenuDelay = 3.f;
}

void AParanormalGameMode::HandlePlayerDeath(AController* DeadController)
{
	if (!DeadController)
	{
		return;
	}

	// Menüye dönüş respawn'dan ÖNCELİKLİ: ikisi birden açıksa oyuncu hem doğup hem
	// menüye gitmeye çalışırdı
	if (bReturnToMenuOnDeath)
	{
		FTimerHandle MenuTimerHandle;
		TWeakObjectPtr<AController> WeakController(DeadController);

		GetWorldTimerManager().SetTimer(MenuTimerHandle, [this, WeakController]()
		{
			if (WeakController.IsValid())
			{
				ReturnPlayerToMenu(WeakController.Get());
			}
		}, FMath::Max(ReturnToMenuDelay, 0.01f), false);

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

void AParanormalGameMode::ReturnPlayerToMenu(AController* Controller)
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC || MenuLevelName.IsNone())
	{
		return;
	}

	// Host/standalone: haritayı doğrudan aç. Uzak client: ClientTravel ile kendi
	// makinesinde menü haritasına geç (bu, oturumdan kopmak anlamına gelir).
	if (PC->IsLocalController())
	{
		UGameplayStatics::OpenLevel(this, MenuLevelName);
	}
	else
	{
		PC->ClientTravel(MenuLevelName.ToString(), ETravelType::TRAVEL_Absolute);
	}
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
