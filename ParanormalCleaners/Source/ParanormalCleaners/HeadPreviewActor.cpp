// Fill out your copyright notice in the Description page of Project Settings.

#include "HeadPreviewActor.h"
#include "HeadAnimationComponent.h"
#include "ParanormalGameInstance.h"
#include "PlayerHeadTypes.h"
#include "Components/SkeletalMeshComponent.h"

AHeadPreviewActor::AHeadPreviewActor()
{
	PrimaryActorTick.bCanEverTick = true;

	BodyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BodyMesh"));
	SetRootComponent(BodyMesh);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadAnimComp = CreateDefaultSubobject<UHeadAnimationComponent>(TEXT("HeadAnimComp"));

	// Menüde kafayı GÖRMEK istiyoruz: FPS'teki "kendi kafanı görme" kısıtı burada kapalı
	HeadAnimComp->bOwnerNoSee = false;

	HeadAttachSocket = TEXT("KafaSoketi");
	TurntableSpeed = 0.f;
}

void AHeadPreviewActor::BeginPlay()
{
	Super::BeginPlay();

	ShowSelectedHead();
}

void AHeadPreviewActor::ShowHead(FName HeadId)
{
	if (!HeadAnimComp || !BodyMesh)
	{
		return;
	}

	UParanormalGameInstance* GI = UParanormalGameInstance::Get(this);
	UPlayerHeadDataAsset* Data = GI ? GI->GetHeadData() : nullptr;
	if (!Data)
	{
		return;
	}

	const FHeadDefinition* HeadDef = Data->FindHead(HeadId);
	if (!HeadDef)
	{
		HeadDef = Data->FindHead(Data->GetDefaultHeadId());
	}

	if (HeadDef)
	{
		HeadAnimComp->ApplyHead(*HeadDef, BodyMesh, HeadAttachSocket);
	}
}

void AHeadPreviewActor::ShowSelectedHead()
{
	if (UParanormalGameInstance* GI = UParanormalGameInstance::Get(this))
	{
		ShowHead(GI->GetSelectedHeadId());
	}
}

void AHeadPreviewActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!FMath::IsNearlyZero(TurntableSpeed))
	{
		AddActorLocalRotation(FRotator(0.f, TurntableSpeed * DeltaTime, 0.f));
	}
}
