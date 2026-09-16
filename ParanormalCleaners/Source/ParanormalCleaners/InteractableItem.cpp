// Fill out your copyright notice in the Description page of Project Settings.


#include "InteractableItem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "ParanormalCharacter.h"
#include "ThrowableComponent.h"
#include "PossessableComponent.h"

// Sets default values
AInteractableItem::AInteractableItem()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Replikasyonu aktif et: eşya konumu/durumu tüm client'lara yayılsın
	bReplicates = true;
	SetReplicateMovement(true);

	// Create and setup StaticMeshComponent as Root
	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMeshComp"));
	RootComponent = StaticMeshComp;
	StaticMeshComp->SetIsReplicated(true);
	StaticMeshComp->SetCollisionProfileName(TEXT("PhysicsActor"));
	StaticMeshComp->SetSimulatePhysics(true);

	// Create and setup CollisionSphereComponent attached to Root
	CollisionSphereComp = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphereComp"));
	CollisionSphereComp->SetupAttachment(RootComponent);
	CollisionSphereComp->SetSphereRadius(150.f);
	// Varsayılan "BlockAll" profili karakteri ve diğer fizik nesnelerini fiziksel olarak engeller;
	// bu küre sadece ileride yakınlık algılama/UI amaçlı olduğu için overlap-only olmalı.
	CollisionSphereComp->SetCollisionProfileName(TEXT("OverlapAllDynamic"));

	// Default property values
	ItemWeight = 1.0f;
	bIsPickedUp = false;
}

// Called when the game starts or when spawned
void AInteractableItem::BeginPlay()
{
	Super::BeginPlay();
}

// Called every frame
void AInteractableItem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Setup replicated properties
void AInteractableItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AInteractableItem, bIsPickedUp);
}

void AInteractableItem::Interact(AParanormalCharacter* Interactor)
{
	if (!Interactor) return;

	// Yetki tek noktada: sahiplik/tutma durumu sadece sunucuda değişir
	if (!HasAuthority()) return;

	bIsPickedUp = true;
	SetOwner(Interactor);

	// Fizik/çarpışma AttachToComponent'ten ÖNCE kapatılmalı: fizik simülasyonu açıkken
	// bileşen parent transformunu takip etmez, bu yüzden eşya socket'e ışınlanmaz ve
	// haritadaki eski konumunda kalır. Sunucuda RepNotify otomatik tetiklenmediği için manuel çağrılır.
	OnRep_IsPickedUp();

	// Öncelik: karakter mesh'i üzerindeki "HoldSocket"; yoksa RootComponent (yine "HoldSocket" varsa onu kullanır)
	USceneComponent* AttachTarget = Interactor->GetMesh() ? Cast<USceneComponent>(Interactor->GetMesh()) : Interactor->GetRootComponent();
	const FName SocketName = (AttachTarget && AttachTarget->DoesSocketExist(TEXT("HoldSocket"))) ? FName(TEXT("HoldSocket")) : NAME_None;

	AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);

	// Soket tek, ama her mesh'in pivotu başka yerde (bkz. HoldOffset'in tanımı).
	// Snap eşyayı pivotundan sokete oturtur; bu satır onu kabzasından tutulacak
	// hâle getirir. Ölçek DEĞİŞTİRİLMEZ — eşya kendi boyutunu korur.
	if (SocketName != NAME_None)
	{
		SetActorRelativeLocation(HoldOffset.GetLocation());
		SetActorRelativeRotation(HoldOffset.GetRotation());
	}

	// Generic, davranış-tipine-özel-olmayan hook: eşyada bir ThrowableComponent varsa (yoksa hiçbir
	// şey olmaz), önceki fırlatmadan kalmış olabilecek trail'i anında temizler. AInteractableItem
	// throwable mantığını BİLMİYOR, sadece "böyle bir component varsa uyar" diyor — FindComponentByClass
	// deseni ParanormalCharacter'daki Throw/Melee dispatch ile birebir aynı.
	if (UThrowableComponent* Throwable = FindComponentByClass<UThrowableComponent>())
	{
		Throwable->StopTrail();
	}
}

void AInteractableItem::Drop()
{
	if (!HasAuthority()) return;

	AActor* PreviousOwner = GetOwner();

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// Eşya ayrıldığı anda hâlâ karakterin kapsülüyle iç içedir (elde/socket'teyken collision kapalıydı).
	// Fizik/collision'ı tekrar açmadan önce karakterin baktığı yöne doğru güvenli mesafeye itmezsek,
	// ani derin penetrasyon (deep penetration) hem eşyayı hem de karakteri şiddetle fırlatır.
	if (PreviousOwner)
	{
		constexpr float SafeDropDistance = 80.f;
		SetActorLocation(GetActorLocation() + PreviousOwner->GetActorForwardVector() * SafeDropDistance, false);
	}

	bIsPickedUp = false;
	SetOwner(nullptr);

	// Sunucuda RepNotify otomatik tetiklenmediği için görsel/collision durumunu manuel uygula
	OnRep_IsPickedUp();
}

void AInteractableItem::Use()
{
	// Temel sınıfta varsayılan davranış yok; kullanılabilir/tüketilebilir alt sınıflar ezer.
}

void AInteractableItem::OnInteract_Implementation(AActor* InteractingActor)
{
	// Sadece mevcut, çalışan Interact() akışına yönlendirir; yeni bir davranış/yetki yolu açmaz.
	if (AParanormalCharacter* Character = Cast<AParanormalCharacter>(InteractingActor))
	{
		Interact(Character);
	}
}

bool AInteractableItem::CanInteract_Implementation() const
{
	// Ele geçirilmiş (uçan/saldıran) eşya alınamaz — yoksa oyuncu yanlışlıkla alıp possession'ı
	// sessizce bozardı (Interact fiziği kapatıp socket'e snap eder). FindComponentByClass deseni
	// mevcut kodla tutarlı; AInteractableItem possession'ın DETAYINI bilmez, "ele geçirilmiş mi" der.
	if (const UPossessableComponent* Possessable = FindComponentByClass<UPossessableComponent>())
	{
		if (Possessable->bIsPossessed)
		{
			return false;
		}
	}

	return !bIsPickedUp;
}

FText AInteractableItem::GetInteractionPrompt_Implementation() const
{
	return FText::FromString(TEXT("Al"));
}

void AInteractableItem::OnRep_IsPickedUp()
{
	if (!StaticMeshComp) return;

	if (bIsPickedUp)
	{
		// Elde taşınırken fizik simülasyonu ve çarpışma tamamen kapalı olmalı
		StaticMeshComp->SetSimulatePhysics(false);
		StaticMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		// Bırakıldığında normal fiziksel nesne davranışına dön
		StaticMeshComp->SetCollisionProfileName(TEXT("PhysicsActor"));
		StaticMeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		StaticMeshComp->SetSimulatePhysics(true);
	}
}
