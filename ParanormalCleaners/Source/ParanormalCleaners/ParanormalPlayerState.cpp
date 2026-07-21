// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalPlayerState.h"
#include "Net/UnrealNetwork.h"

AParanormalPlayerState::AParanormalPlayerState()
{
	Coins = 0;
}

void AParanormalPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AParanormalPlayerState, Coins);
}

bool AParanormalPlayerState::AddCoins(int32 Delta)
{
	if (!HasAuthority())
	{
		return false;
	}

	// Bakiye eksiye düşecekse işlemi reddet (harcama başarısız); ekleme her zaman başarılı
	if (Coins + Delta < 0)
	{
		return false;
	}

	Coins += Delta;

	// Sunucu (listen server dahil) OnRep almaz; event'i manuel tetikle
	OnCoinsChanged(Coins);
	return true;
}

void AParanormalPlayerState::AddMissionScore(float Delta)
{
	if (!HasAuthority())
	{
		return;
	}

	SetScore(GetScore() + Delta);
}

void AParanormalPlayerState::OnRep_Coins()
{
	OnCoinsChanged(Coins);
}
