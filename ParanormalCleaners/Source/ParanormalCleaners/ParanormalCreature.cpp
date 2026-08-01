// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalCreature.h"
#include "CreatureAIController.h"
#include "ParanormalPlayerState.h"
#include "ParanormalGameState.h"
#include "HealthComponent.h"
#include "GhostAnimationComponent.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Engine/Engine.h"

AParanormalCreature::AParanormalCreature()
{
	// Karar mantığı controller'da tick'lendiği için gövdenin kendisi tick'lemez
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	// Sahneye elle konulduğunda da runtime'da spawn edildiğinde de AI otomatik bağlansın;
	// tasarımcının BP'de controller seçmesi gerekmez
	AIControllerClass = ACreatureAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Can/hasar/def olma ortak component'te (oyuncuyla aynı). BP'de MaxHealth: Components > HealthComp.
	HealthComp = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComp"));

	// Prosedürel "süzülen hayalet" görsel katmanı (bkz. UGhostAnimationComponent).
	// Tüm mevcut/yeni BP'ler otomatik alır; idle animasyonu BP'de component'ten atanır.
	GhostAnimComp = CreateDefaultSubobject<UGhostAnimationComponent>(TEXT("GhostAnimComp"));

	AttackDamage = 20.f;
	AttackRange = 180.f;
	AttackCooldown = 1.5f;
	AttackWindupTime = 0.35f;
	AttackImpactRangeMultiplier = 1.6f;
	LastAttackTime = -100.f;
	bAttackWindupActive = false;

	// Banish varsayılanı: prosedürel eriyip yok olma (ragdoll tek tıkla geri açılabilir)
	bUseRagdollOnBanish = false;

	WanderSpeed = 200.f;
	ChaseSpeed = 520.f;
	GetCharacterMovement()->MaxWalkSpeed = WanderSpeed;

	// AI'ın hedefe dönerek yürümesi için: rotasyonu controller değil hareket yönü belirler
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 400.f, 0.f);
	bUseControllerRotationYaw = false;

	BanishCoinReward = 25;
	BanishScoreReward = 100.f;

	// Vertical slice varsayılanı Weakened: mevcut test sahnesi (attack-only banish) çalışmaya
	// devam eder. Ritüelli haritalarda tasarımcı Empowered seçer.
	InitialCreatureState = ECreatureState::Weakened;
	CreatureState = ECreatureState::Weakened;

	// Stun güç durumundan bağımsız ayrı eksen; doğuşta stunsuz
	bIsStunned = false;

	// Possession: doğuşta bir eşyanın içinde değil
	bIsPossessing = false;
}

void AParanormalCreature::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AParanormalCreature, CreatureState);
	DOREPLIFETIME(AParanormalCreature, bIsStunned);
	DOREPLIFETIME(AParanormalCreature, bIsPossessing);
}

void AParanormalCreature::BeginPlay()
{
	Super::BeginPlay();

	// Can event'lerine bağlan: UI kancası, "kim vurdu" AI tepkisi ve def olma politikası
	if (HealthComp)
	{
		HealthComp->OnHealthChanged.AddDynamic(this, &AParanormalCreature::HandleHealthChanged);
		HealthComp->OnDamaged.AddDynamic(this, &AParanormalCreature::HandleDamaged);
		HealthComp->OnDeath.AddDynamic(this, &AParanormalCreature::HandleBanish);
	}

	// Doğduğu güç durumunu uygula (sunucu; farklıysa client'lara OnRep ile yayılır).
	// SetCreatureState aynı duruma geçişi yok saydığı için varsayılan Weakened'da no-op'tur.
	if (HasAuthority())
	{
		SetCreatureState(InitialCreatureState);
	}
}

void AParanormalCreature::SetCreatureState(ECreatureState NewState)
{
	// Sadece sunucu karar verir; Banished son duraktır (def edilmiş yaratık geri güçlenemez)
	if (!HasAuthority() || CreatureState == NewState || CreatureState == ECreatureState::Banished)
	{
		return;
	}

	const ECreatureState OldState = CreatureState;
	CreatureState = NewState;

	// Sunucu (listen host dahil) OnRep almaz; delegate + BP kancasını elle tetikle
	OnCreatureStateChanged.Broadcast(NewState, OldState);
	OnCreatureStateVisuals(NewState, OldState);
}

void AParanormalCreature::OnRep_CreatureState(ECreatureState OldState)
{
	OnCreatureStateChanged.Broadcast(CreatureState, OldState);
	OnCreatureStateVisuals(CreatureState, OldState);
}

float AParanormalCreature::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// Empowered: hasar Super'a (dolayısıyla OnTakeAnyDamage'e ve HealthComp'a) hiç ulaşmaz.
	// Ama saldırı bedava değildir: yaratık yine saldırana yönelir (görüş dışından bıçak atıp
	// "nasılsa ölümsüz, tepki de vermez" taktiği çalışmasın) ve "işlemedi" FX'i herkese oynar.
	if (HasAuthority() && CreatureState == ECreatureState::Empowered && !IsBanished())
	{
		if (EventInstigator && EventInstigator->GetPawn())
		{
			if (ACreatureAIController* AI = Cast<ACreatureAIController>(GetController()))
			{
				AI->NotifyDamagedBy(EventInstigator->GetPawn());
			}
		}

		MulticastDamageIgnoredFX(DamageCauser);
		return 0.f;
	}

	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

bool AParanormalCreature::IsBanished() const
{
	return HealthComp && HealthComp->IsDead();
}

void AParanormalCreature::ForceBanish(AController* Banisher)
{
	// Empowered dokunulmazlığı TakeDamage'da yaşar; HealthComp->Kill hasar akışına HİÇ girmez,
	// canı sıfırlayıp OnDeath'i tetikler — dolayısıyla HandleBanish tüm normal banish sonuçlarını
	// (durum=Banished, ödül, GameState bildirimi, AI durdurma, ragdoll) tek noktadan çalıştırır.
	if (!HasAuthority() || IsBanished() || !HealthComp)
	{
		return;
	}

	HealthComp->Kill(Banisher);
}

void AParanormalCreature::ApplyStun(float Duration)
{
	if (!HasAuthority() || IsBanished())
	{
		return;
	}

	const bool bWasStunned = bIsStunned;
	bIsStunned = true;

	// Stun bekleyen wind-up saldırısını keser: donmuş yaratık vuruş tamamlayamaz
	CancelPendingAttack();

	if (Duration > 0.f)
	{
		// Zaten stunluysa kalan süreyle karşılaştır: üst üste binen tuzaklar birbirini
		// KISALTMASIN (uzun stun'ın üstüne kısa stun gelince toplam süre düşmemeli)
		float RemainingTime = 0.f;
		if (bWasStunned && GetWorldTimerManager().IsTimerActive(StunTimerHandle))
		{
			RemainingTime = GetWorldTimerManager().GetTimerRemaining(StunTimerHandle);
		}

		const float FinalDuration = FMath::Max(RemainingTime, Duration);
		GetWorldTimerManager().SetTimer(StunTimerHandle, this, &AParanormalCreature::EndStun, FinalDuration, false);
	}
	else
	{
		// Süresiz stun (bind zone): varsa eski süreli timer'ı iptal et — yalnızca EndStun/def çözer
		GetWorldTimerManager().ClearTimer(StunTimerHandle);
	}

	// Yeni başlayan stun için görsel/bildirim bir kez (tekrar stunlamak FX'i spam'lemesin).
	// Sunucu (listen host) OnRep almaz; kancayı elle tetikle (client'larda OnRep_IsStunned yapar).
	if (!bWasStunned)
	{
		OnStunned();
	}
}

void AParanormalCreature::EndStun()
{
	if (!HasAuthority() || !bIsStunned)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(StunTimerHandle);
	bIsStunned = false;

	// Sunucu (listen host) OnRep almaz; kancayı elle tetikle
	OnStunEnded();
}

void AParanormalCreature::OnRep_IsStunned()
{
	if (bIsStunned)
	{
		OnStunned();
	}
	else
	{
		OnStunEnded();
	}
}

void AParanormalCreature::EnterPossession(const FVector& VesselLocation)
{
	// Zaten bir eşyanın içindeyse veya def edildiyse yeni possession başlamaz
	if (!HasAuthority() || bIsPossessing || IsBanished())
	{
		// GEÇİCİ TEŞHİS: sessiz red kalmasın (doğrulanınca silinecek)
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, FString::Printf(TEXT("[Yaratik] EnterPossession REDDEDILDI: %s (possessing=%d banished=%d)"), *GetName(), bIsPossessing ? 1 : 0, IsBanished() ? 1 : 0));
		return;
	}

	bIsPossessing = true;

	// Eşyaya giren yaratık bekleyen saldırısını tamamlayamaz
	CancelPendingAttack();

	// AI'ı hemen durdur (controller Tick'i de IsPossessing() ile duraklayacak ama bekleme olmasın)
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}

	// Sunucu (listen host) OnRep almaz; gizlenme görsellerini + kancayı elle uygula
	ApplyPossessionVisuals(true);
	OnEnterPossession();

	// GEÇİCİ TEŞHİS: hangi yaratık gizlendi + sahnede toplam kaç yaratık var (çoklu yaratık
	// karışıklığını yakalamak için; doğrulanınca silinecek)
	if (GEngine)
	{
		TArray<AActor*> AllCreatures;
		UGameplayStatics::GetAllActorsOfClass(this, AParanormalCreature::StaticClass(), AllCreatures);
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Cyan, FString::Printf(TEXT("[Yaratik] GIZLENDI: %s / sahnedeki toplam yaratik: %d / gizli mi: %d"), *GetName(), AllCreatures.Num(), IsHidden() ? 1 : 0));
	}
}

void AParanormalCreature::ExitPossession(const FVector& VesselLocation, bool bEscape)
{
	if (!HasAuthority() || !bIsPossessing)
	{
		return;
	}

	// Belireceği konumu belirle: kaçışsa oyunculardan uzak bir nav noktası, değilse eşyanın konumu
	FVector ReappearLocation = VesselLocation;
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		if (bEscape)
		{
			// Kap yok edildi: uzakta yeniden belir (savunmasız pencere yok, kaçışçı/korkutucu his).
			// Geniş yarıçapta rastgele erişilebilir nokta; bulunamazsa eşyanın konumunda belirir.
			FNavLocation FarPoint;
			if (NavSys->GetRandomReachablePointInRadius(VesselLocation, 3000.f, FarPoint))
			{
				ReappearLocation = FarPoint.Location;
			}
		}
		else
		{
			// Normal bitiş: eşyanın konumunu navmesh'e izdüşür (zeminde geçerli nokta olsun)
			FNavLocation Projected;
			if (NavSys->ProjectPointToNavigation(VesselLocation, Projected, FVector(200.f, 200.f, 500.f)))
			{
				ReappearLocation = Projected.Location;
			}
		}
	}

	// Önce ışınla (client'lar bIsPossessing=false OnRep'iyle görünür olduğunda doğru yerde olsun),
	// sonra görünürlüğü/collision'ı geri getir
	SetActorLocation(ReappearLocation, false, nullptr, ETeleportType::TeleportPhysics);

	bIsPossessing = false;

	// Sunucu (listen host) OnRep almaz; geri getirme görsellerini + kancayı elle uygula
	ApplyPossessionVisuals(false);
	OnExitPossession();
}

void AParanormalCreature::OnRep_IsPossessing()
{
	ApplyPossessionVisuals(bIsPossessing);
	if (bIsPossessing)
	{
		OnEnterPossession();
	}
	else
	{
		OnExitPossession();
	}
}

void AParanormalCreature::ApplyPossessionVisuals(bool bHide)
{
	// Def edilmiş (ragdoll) yaratıkta possession görsellerini uygulama — çelişen collision/hareket durumu
	if (IsBanished())
	{
		return;
	}

	// OYNANIŞ her zaman ANINDA: collision/hareket görsel geçişi beklemez (kaybolma
	// animasyonu oynarken yaratığın içinden geçilebilir olması İSTENEN davranış)
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(bHide ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}

	if (GetCharacterMovement())
	{
		if (bHide)
		{
			GetCharacterMovement()->DisableMovement();
		}
		else
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
	}

	// GÖRSEL geçişli: girişte küçülerek kaybol (gizleme geçiş sonunda component'te),
	// çıkışta hemen görünür olup küçükten büyü. Görsel katman pasifse (dedicated) eski
	// anında gizle/göster davranışı.
	if (bHide)
	{
		if (GhostAnimComp && GhostAnimComp->IsVisualActive())
		{
			GhostAnimComp->StartPossessionVanish();
		}
		else
		{
			SetActorHiddenInGame(true);
		}
	}
	else
	{
		SetActorHiddenInGame(false);
		if (GhostAnimComp && GhostAnimComp->IsVisualActive())
		{
			GhostAnimComp->StartPossessionAppear();
		}
	}
}

void AParanormalCreature::HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue)
{
	OnCreatureHealthChanged(NewHealth, MaxHealthValue);
}

void AParanormalCreature::HandleDamaged(UHealthComponent* HC, float Damage, AController* InstigatedBy, AActor* DamageCauser)
{
	// "İntikam": görüş dışından vurulsa bile saldırana yönelsin — köşeden bıçak atıp
	// saklanan oyuncu bedavaya yaratık eritemesin. (OnDamaged yalnızca sunucuda tetiklenir.)
	if (InstigatedBy && InstigatedBy->GetPawn())
	{
		if (ACreatureAIController* AI = Cast<ACreatureAIController>(GetController()))
		{
			AI->NotifyDamagedBy(InstigatedBy->GetPawn());
		}
	}
}

bool AParanormalCreature::PerformAttack(AActor* Target)
{
	// bAttackWindupActive: wind-up sürerken ikinci saldırı başlamaz (cooldown'dan bağımsız kilit)
	if (!HasAuthority() || IsBanished() || !Target || bAttackWindupActive)
	{
		return false;
	}

	if (GetWorld()->GetTimeSeconds() - LastAttackTime < AttackCooldown)
	{
		return false;
	}

	// Menzil kontrolü %20 toleranslı: hedef tam sınırda kıpırdanırken saldırının
	// sürekli iptal olup yaratığın aptal görünmesini engeller
	if (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) > AttackRange * 1.2f)
	{
		return false;
	}

	// Cooldown wind-up BAŞINDA sayılır: saldırı ritmi (başlangıçtan başlangıca) eski
	// davranışla aynı kalır; AI'ın "true = saldırı başlatıldı" sözleşmesi de korunur —
	// CreatureAIController'da hiçbir değişiklik gerekmez.
	LastAttackTime = GetWorld()->GetTimeSeconds();
	PendingAttackTarget = Target;
	bAttackWindupActive = true;

	// Görsel HEMEN başlar (geri çekilme + BP kancası); hasar AttackWindupTime sonra
	// DeliverAttackDamage'da yeniden doğrulanarak iner — oyuncunun kaçma penceresi bu aralıktır
	MulticastAttackWindupFX(Target);
	GetWorldTimerManager().SetTimer(AttackWindupTimerHandle, this, &AParanormalCreature::DeliverAttackDamage, AttackWindupTime, false);

	return true;
}

void AParanormalCreature::DeliverAttackDamage()
{
	// Timer yalnızca sunucuda kurulur; yine de otorite kontrolü kalsın (savunmacı)
	if (!HasAuthority())
	{
		return;
	}

	bAttackWindupActive = false;

	// Wind-up sırasında dünya değişmiş olabilir: def edildik / stunlandık / eşyaya girdik /
	// hedef yok oldu → hasar SESSİZCE iptal (vuruş FX'i de oynamaz, yarım kalmış saldırı hissi doğru)
	AActor* Target = PendingAttackTarget.Get();
	PendingAttackTarget = nullptr;

	if (IsBanished() || bIsStunned || bIsPossessing || !Target)
	{
		return;
	}

	// VURUŞ menzili: başlatma toleransından (1.2) daha cömert (1.6) — wind-up boyunca
	// geri kaçan ama kararlı sprint atmayan oyuncu yine yer (bkz. header gerekçesi)
	if (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) > AttackRange * AttackImpactRangeMultiplier)
	{
		return;
	}

	// GEÇİCİ TEŞHİS: saldırının gerçekten uygulandığı ekranda görünsün (doğrulanınca silinecek)
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange, FString::Printf(TEXT("[Yaratik] SALDIRI VURDU: %s -> %.0f hasar"), *Target->GetName(), AttackDamage));

	UGameplayStatics::ApplyDamage(Target, AttackDamage, GetController(), this, UDamageType::StaticClass());

	// Vuruş animasyonu/sesi her makinede görülsün (öne atılma + BP OnAttackPerformed)
	MulticastAttackFX(Target);
}

void AParanormalCreature::CancelPendingAttack()
{
	if (!HasAuthority() || !bAttackWindupActive)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AttackWindupTimerHandle);
	bAttackWindupActive = false;
	PendingAttackTarget = nullptr;
}

void AParanormalCreature::SetChasing(bool bChasing)
{
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->MaxWalkSpeed = bChasing ? ChaseSpeed : WanderSpeed;
	}
}

void AParanormalCreature::HandleBanish(UHealthComponent* HC, AController* BanisherController)
{
	// --- TÜM makinelerde: def görselleri ---
	ApplyBanishVisuals();
	OnBanished();

	// --- Yalnızca sunucuda: ödül + AI durdurma + görev bildirimi ---
	if (!HasAuthority())
	{
		return;
	}

	// Güç durumu sözleşmesini kapat: Banished son durumdur (AI/UI dinleyicileri de duyar)
	SetCreatureState(ECreatureState::Banished);

	// Ödül: def eden oyuncunun PlayerState'ine coin + puan (instigator zinciri
	// ThrowableComponent/MeleeComponent'te dolduruluyor)
	if (BanisherController)
	{
		if (AParanormalPlayerState* PS = BanisherController->GetPlayerState<AParanormalPlayerState>())
		{
			PS->AddCoins(BanishCoinReward);
			PS->AddMissionScore(BanishScoreReward);
		}
	}

	// GameState'e global "yaratık def edildi" bildirimi (görev ilerlemesi buna bağlanır)
	if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
	{
		GS->NotifyCreatureBanished(this, BanisherController);
	}

	// Def edildi: bekleyen süreli stun timer'ı ceset üzerinde EndStun tetiklemesin,
	// bekleyen wind-up saldırısı da ölü yaratıktan hasar vurmasın
	GetWorldTimerManager().ClearTimer(StunTimerHandle);
	CancelPendingAttack();

	// AI controller'ı ayır ve yok et; ceset bir süre sahnede kalıp temizlenir.
	// İleride dissolve VFX gelince süre efekte göre ayarlanır.
	DetachFromControllerPendingDestroy();
	SetLifeSpan(8.f);
}

void AParanormalCreature::ApplyBanishVisuals()
{
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (GetCharacterMovement())
	{
		GetCharacterMovement()->DisableMovement();
	}

	// Görsel seçim: ragdoll (eski davranış, tek tıkla geri) ya da prosedürel eriyip
	// yok olma. Dedicated server'da GhostAnimComp pasiftir — görsel yok, SetLifeSpan(8)
	// aktörü yine temizler.
	if (bUseRagdollOnBanish)
	{
		if (GetMesh())
		{
			GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
			GetMesh()->SetSimulatePhysics(true);
		}
	}
	else if (GhostAnimComp && GhostAnimComp->IsVisualActive())
	{
		GhostAnimComp->StartBanishDissolve();
	}
}

void AParanormalCreature::MulticastAttackFX_Implementation(AActor* Target)
{
	// Vuruş anı: öne atılma (prosedürel) + BP kancası
	if (GhostAnimComp)
	{
		GhostAnimComp->NotifyAttackImpact();
	}

	OnAttackPerformed(Target);
}

void AParanormalCreature::MulticastAttackWindupFX_Implementation(AActor* Target)
{
	// Wind-up başlangıcı: geriye gerilme (prosedürel) + BP kancası
	if (GhostAnimComp)
	{
		GhostAnimComp->NotifyAttackWindup(AttackWindupTime);
	}

	OnAttackWindup(Target);
}

void AParanormalCreature::MulticastDamageIgnoredFX_Implementation(AActor* DamageCauser)
{
	OnDamageIgnored(DamageCauser);
}
