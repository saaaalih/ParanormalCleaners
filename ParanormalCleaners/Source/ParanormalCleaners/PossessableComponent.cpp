// Fill out your copyright notice in the Description page of Project Settings.


#include "PossessableComponent.h"
#include "ParanormalCreature.h"
#include "ParanormalCharacter.h"
#include "ParanormalNoiseEmitter.h"
#include "ThrowableComponent.h"
#include "InteractableItem.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"

UPossessableComponent::UPossessableComponent()
{
	// Davranış timer/impuls güdümlü akar (lunge timer, çarpma event'i); per-frame tick gerekmez.
	PrimaryComponentTick.bCanEverTick = false;

	// Durum (bIsPossessed / PossessingCreature) tüm client'lara replike olmalı; owner actor'lar
	// (AInteractableItem / ADestructibleProp) zaten bReplicates=true.
	SetIsReplicatedByDefault(true);

	bCanBePossessed = true;
	PossessionDuration = 12.f;

	TargetSearchRadius = 2500.f;
	LungeInterval = 1.2f;
	LungeImpulse = 900.f;
	LungeUpImpulse = 200.f;
	InitialRiseImpulse = 300.f;

	ContactDamage = 15.f;
	ContactDamageCooldown = 0.8f;
	LastContactDamageTime = -100.f;

	LungeNoiseLoudness = 2.f;

	bIsPossessed = false;
	PossessingCreature = nullptr;
	bPhysicsWasSimulating = false;
}

void UPossessableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPossessableComponent, bIsPossessed);
	DOREPLIFETIME(UPossessableComponent, PossessingCreature);
}

void UPossessableComponent::BeginPlay()
{
	Super::BeginPlay();

	// Temas hasarı için Hit event'leri: possession sırasında oyuncuya çarpınca tetiklenir.
	// (ThrowableComponent de aynı event'e bağlanabilir; çakışma yok — possession sırasında
	// throwable'ın kendi hasar/kırılma mantığı SetSuspended ile susturulur, bkz. ServerStartPossession.)
	if (UPrimitiveComponent* Prim = GetOwnerPrimitive())
	{
		Prim->SetNotifyRigidBodyCollision(true);
		Prim->OnComponentHit.AddDynamic(this, &UPossessableComponent::OnOwnerHit);
	}

	// Kap yok edilirse (prop canı bitip Destroy vb.) ele geçirilmiş yaratığın kaçmasını yakala
	if (AActor* Owner = GetOwner())
	{
		Owner->OnDestroyed.AddDynamic(this, &UPossessableComponent::OnOwnerDestroyed);
	}
}

UPrimitiveComponent* UPossessableComponent::GetOwnerPrimitive() const
{
	AActor* Owner = GetOwner();
	return Owner ? Cast<UPrimitiveComponent>(Owner->GetRootComponent()) : nullptr;
}

bool UPossessableComponent::CanBePossessed() const
{
	AActor* Owner = GetOwner();
	if (!bCanBePossessed || bIsPossessed || !IsValid(Owner))
	{
		return false;
	}

	// Oyuncunun elindeki eşya ele geçirilemez (elde tutuluyorken uçamaz)
	if (const AInteractableItem* Item = Cast<AInteractableItem>(Owner))
	{
		if (Item->bIsPickedUp)
		{
			return false;
		}
	}

	return true;
}

bool UPossessableComponent::ServerStartPossession(AParanormalCreature* Possessor)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !Possessor || !CanBePossessed())
	{
		// GEÇİCİ TEŞHİS: red nedeni ekranda görünsün (possession akışı doğrulanınca silinecek)
		if (GEngine)
		{
			const TCHAR* Reason = !Owner ? TEXT("owner yok") : !Owner->HasAuthority() ? TEXT("yetki yok (client)") : !Possessor ? TEXT("Possessor pini BOS") : TEXT("esya uygun degil (CanBePossessed=false)");
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("[Possession] RED: %s"), Reason));
		}
		return false;
	}

	// Yaratık zaten bir eşyanın içindeyse veya def edildiyse EnterPossession sessizce reddeder;
	// o durumda eşyayı "possessed" işaretleyip true dönmek YALANCI BAŞARI olurdu (eşya sahipsiz
	// uçar, çağıran taraf da başladı sanırdı). Reddi burada, durum değiştirilmeden önce yakala.
	if (Possessor->IsPossessing() || Possessor->IsBanished())
	{
		// GEÇİCİ TEŞHİS
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("[Possession] RED: yaratik %s"), Possessor->IsPossessing() ? TEXT("zaten bir esyanin icinde") : TEXT("def edilmis")));
		return false;
	}

	bIsPossessed = true;
	PossessingCreature = Possessor;
	LastContactDamageTime = -100.f;

	// Yaratık gövdesini eşyanın İÇİNE al: gizlenir, AI durur ("bir anda yaratık kayboldu")
	Possessor->EnterPossession(Owner->GetActorLocation());

	// GEÇİCİ TEŞHİS: neyin posseslendiği + fizik gövdesinin durumu ekranda görünsün
	if (GEngine)
	{
		UPrimitiveComponent* DebugPrim = GetOwnerPrimitive();
		const TCHAR* PhysInfo = !DebugPrim ? TEXT("ROOT PRIMITIVE YOK (fizik calismaz!)") : DebugPrim->Mobility != EComponentMobility::Movable ? TEXT("MOBILITY MOVABLE DEGIL (ucamaz!)") : TEXT("fizik OK");
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Cyan, FString::Printf(TEXT("[Possession] BASLADI: %s / yaratik: %s / %s"), *Owner->GetName(), *Possessor->GetName(), PhysInfo));
	}

	// Eşya fiziğini canlandır + hareketini replike et ki tüm client'lar uçuşu görsün.
	// Elde tutuluyorken CanBePossessed zaten engelledi, o yüzden burada eşya serbest kabul edilir.
	if (UPrimitiveComponent* Prim = GetOwnerPrimitive())
	{
		bPhysicsWasSimulating = Prim->IsSimulatingPhysics();
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Prim->SetSimulatePhysics(true);
		Owner->SetReplicateMovement(true);

		// Yerden kalksın: tek seferlik yukarı itki (havada süzülme hissinin başlangıcı)
		if (InitialRiseImpulse > 0.f)
		{
			Prim->AddImpulse(FVector(0.f, 0.f, InitialRiseImpulse), NAME_None, true);
		}
	}

	// Aynı eşyada ThrowableComponent varsa possession süresince onun çarpma-hasarı/kırılma mantığını
	// sustur — yoksa uçan bıçak hem possession hem throwable hasarı verir / erken kırılıp possession'ı
	// bozardı. Bilgi-gizli: possession throwable'ın DETAYINI bilmez, sadece "varsa askıya al" der.
	if (UThrowableComponent* Throwable = Owner->FindComponentByClass<UThrowableComponent>())
	{
		Throwable->SetSuspended(true);
	}

	// Timer'lar: periyodik savrulma + toplam süre (0 = süresiz)
	GetWorld()->GetTimerManager().SetTimer(LungeTimerHandle, this, &UPossessableComponent::HandleLungeTimer, LungeInterval, true, LungeInterval);
	if (PossessionDuration > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(DurationTimerHandle, this, &UPossessableComponent::HandleDurationExpired, PossessionDuration, false);
	}

	// Tüm makinelerde başlangıç kancası (parlayan gözler/aura). Sunucu (listen host) da alsın diye
	// multicast; ayrıca client'lar bIsPossessed replikasyonuyla durumu bilir.
	MulticastPossessionStateChanged(true);

	return true;
}

void UPossessableComponent::ServerEndPossession()
{
	if (AActor* Owner = GetOwner())
	{
		if (Owner->HasAuthority())
		{
			// Normal bitiş: kap sağlam, yaratık eşyanın konumunda tekrar belirir (kaçış değil)
			EndPossession(false);
		}
	}
}

void UPossessableComponent::HandleDurationExpired()
{
	EndPossession(false);
}

void UPossessableComponent::EndPossession(bool bVesselDestroyed)
{
	AActor* Owner = GetOwner();
	if (!bIsPossessed || !Owner || !Owner->HasAuthority())
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(LungeTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(DurationTimerHandle);

	// Yaratığı geri çıkar: kap yok olduysa KAÇAR (uzakta belirir), normal bitişse eşyanın konumunda belirir.
	if (PossessingCreature)
	{
		PossessingCreature->ExitPossession(Owner->GetActorLocation(), bVesselDestroyed);
	}

	// ThrowableComponent askısını kaldır (kap yok edilmiyorsa; edilecekse zaten önemsiz)
	if (!bVesselDestroyed)
	{
		if (UThrowableComponent* Throwable = Owner->FindComponentByClass<UThrowableComponent>())
		{
			Throwable->SetSuspended(false);
		}

		// Fizik durumunu possession öncesine döndür (prop: statik/uyur haline)
		if (UPrimitiveComponent* Prim = GetOwnerPrimitive())
		{
			if (!bPhysicsWasSimulating)
			{
				Prim->SetSimulatePhysics(false);
			}
		}
	}

	bIsPossessed = false;
	PossessingCreature = nullptr;

	MulticastPossessionStateChanged(false);
}

void UPossessableComponent::HandleLungeTimer()
{
	AActor* Owner = GetOwner();
	if (!bIsPossessed || !Owner || !Owner->HasAuthority())
	{
		return;
	}

	UPrimitiveComponent* Prim = GetOwnerPrimitive();
	AActor* Target = FindNearestPlayer();
	if (!Prim || !Target)
	{
		// Menzilde oyuncu yok: bu turda savrulma. Süre/lunge timer'ları çalışmaya devam eder.
		return;
	}

	const FVector ToTarget = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal();
	const FVector Impulse = ToTarget * LungeImpulse + FVector(0.f, 0.f, LungeUpImpulse);
	Prim->AddImpulse(Impulse, NAME_None, true);

	// Uçan/çığlık atan eşya gürültülüdür: gürültü motoruna rapor (sorumsuz ses; konuma çeker)
	if (LungeNoiseLoudness > 0.f)
	{
		UParanormalNoiseEmitter::EmitNoise(this, Owner, Owner->GetActorLocation(), LungeNoiseLoudness, nullptr);
	}

	MulticastLungeFX(Target->GetActorLocation());
}

void UPossessableComponent::OnOwnerHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	AActor* Owner = GetOwner();

	// Yalnızca ele geçirilmişken + sunucuda + geçerli bir oyuncuya çarptıysa
	if (!bIsPossessed || !Owner || !Owner->HasAuthority() || !OtherActor || OtherActor == Owner)
	{
		return;
	}

	AParanormalCharacter* PlayerChar = Cast<AParanormalCharacter>(OtherActor);
	if (!PlayerChar || PlayerChar->IsDead())
	{
		return;
	}

	// Çarpma hasarı erimesin: aynı seride kısa cooldown
	if (GetWorld()->GetTimeSeconds() - LastContactDamageTime < ContactDamageCooldown)
	{
		return;
	}
	LastContactDamageTime = GetWorld()->GetTimeSeconds();

	// Instigator = yaratığın controller'ı: bu "yaratık saldırısı"dır, dost ateşi DEĞİL
	// (oyuncu HandleDamagedForLedger yalnızca vuran PlayerController ise FF sayar).
	AController* CreatureController = PossessingCreature ? PossessingCreature->GetController() : nullptr;

	// GEÇİCİ TEŞHİS: possessed eşyanın temas hasarı ekranda görünsün (doğrulanınca silinecek)
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Orange, FString::Printf(TEXT("[Possession] TEMAS HASARI: %s -> %.0f hasar (%s)"), *OtherActor->GetName(), ContactDamage, *Owner->GetName()));

	UGameplayStatics::ApplyDamage(OtherActor, ContactDamage, CreatureController, Owner, UDamageType::StaticClass());
}

void UPossessableComponent::OnOwnerDestroyed(AActor* DestroyedActor)
{
	// Kap yok edildi (prop canı bitti / kırıldı): ele geçirilmişse yaratık KAÇAR (uzakta belirir).
	if (bIsPossessed && GetOwner() && GetOwner()->HasAuthority())
	{
		EndPossession(true);
	}
}

AActor* UPossessableComponent::FindNearestPlayer() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	TArray<AActor*> Players;
	UGameplayStatics::GetAllActorsOfClass(this, AParanormalCharacter::StaticClass(), Players);

	AActor* Best = nullptr;
	float BestDistSq = TargetSearchRadius * TargetSearchRadius;
	const FVector Origin = Owner->GetActorLocation();

	for (AActor* Actor : Players)
	{
		const AParanormalCharacter* PlayerChar = Cast<AParanormalCharacter>(Actor);
		if (!PlayerChar || PlayerChar->IsDead())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Origin, Actor->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Actor;
		}
	}

	return Best;
}

UPossessableComponent* UPossessableComponent::FindNearestPossessable(AActor* Seeker, float Radius)
{
	if (!Seeker || !Seeker->GetWorld())
	{
		return nullptr;
	}

	UPossessableComponent* Best = nullptr;
	float BestDistSq = Radius * Radius;
	const FVector Origin = Seeker->GetActorLocation();

	// GEÇİCİ TEŞHİS sayaçları: aday bulunamayınca NEDENİ ekrana yazılır (doğrulanınca silinecek)
	int32 NumWithComp = 0, NumNotEligible = 0, NumOutOfRange = 0;

	for (TActorIterator<AActor> It(Seeker->GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		if (Candidate == Seeker)
		{
			continue;
		}

		UPossessableComponent* Comp = Candidate->FindComponentByClass<UPossessableComponent>();
		if (!Comp)
		{
			continue;
		}
		++NumWithComp;

		if (!Comp->CanBePossessed())
		{
			++NumNotEligible;
			continue;
		}

		const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Comp;
		}
		else
		{
			++NumOutOfRange;
		}
	}

	// GEÇİCİ TEŞHİS: sessiz başarısızlık kalmasın — aday yoksa dünya envanteri ekrana yazılır
	if (!Best && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Red, FString::Printf(
			TEXT("[Possession] ADAY YOK: dunyada possessable=%d (uygun degil=%d, menzil disi=%d) / arayan=%s / yaricap=%.0f"),
			NumWithComp, NumNotEligible, NumOutOfRange, *Seeker->GetName(), Radius));
	}

	return Best;
}

void UPossessableComponent::MulticastPossessionStateChanged_Implementation(bool bStarted)
{
	if (bStarted)
	{
		OnPossessionStarted();
	}
	else
	{
		OnPossessionEnded();
	}
}

void UPossessableComponent::MulticastLungeFX_Implementation(FVector TargetLocation)
{
	OnPossessedLunge(TargetLocation);
}

void UPossessableComponent::OnRep_IsPossessed()
{
	// Görsel iş multicast kancalarında (MulticastPossessionStateChanged) yapılıyor; burada şimdilik
	// ek client işi yok. Durum sorgusu (CanBePossessed) client'ta doğru olsun diye replike edilir.
}
