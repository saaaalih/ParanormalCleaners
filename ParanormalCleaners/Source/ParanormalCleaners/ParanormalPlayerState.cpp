// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "ParanormalCharacter.h"
#include "ParanormalGameInstance.h"
#include "PlayerHeadTypes.h"

AParanormalPlayerState::AParanormalPlayerState()
{
	Coins = 0;
}

void AParanormalPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AParanormalPlayerState, Coins);
	DOREPLIFETIME(AParanormalPlayerState, HeadId);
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

void AParanormalPlayerState::ServerSetHeadId_Implementation(FName NewHeadId)
{
	SetHeadId(NewHeadId);
}

void AParanormalPlayerState::SetHeadId(FName NewHeadId)
{
	if (!HasAuthority())
	{
		return;
	}

	// Gelen id'yi listeye karşı doğrula: asset silinmiş, id yanlış yazılmış veya
	// eski bir kayıttan gelmiş olabilir. Bulunamazsa varsayılan kafaya düşeriz.
	if (UParanormalGameInstance* GI = UParanormalGameInstance::Get(this))
	{
		if (UPlayerHeadDataAsset* Data = GI->GetHeadData())
		{
			if (!Data->FindHead(NewHeadId))
			{
				NewHeadId = Data->GetDefaultHeadId();
			}
		}
	}

	HeadId = NewHeadId;

	// Sunucu (listen server dahil) kendi OnRep'ini almaz; sonucu elle uygula
	ApplyHeadToPawn();
	OnHeadChanged(HeadId);
}

void AParanormalPlayerState::ApplyHeadToPawn()
{
	if (AParanormalCharacter* Character = Cast<AParanormalCharacter>(GetPawn()))
	{
		Character->ApplySelectedHead(HeadId);
	}
}

void AParanormalPlayerState::OnRep_HeadId()
{
	ApplyHeadToPawn();
	OnHeadChanged(HeadId);
}
