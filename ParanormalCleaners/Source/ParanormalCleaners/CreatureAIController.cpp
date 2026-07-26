// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAIController.h"
#include "ParanormalCreature.h"
#include "ParanormalCharacter.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Engine/Engine.h"

ACreatureAIController::ACreatureAIController()
{
	PrimaryActorTick.bCanEverTick = true;

	WanderRadius = 1200.f;
	WanderPauseMin = 1.f;
	WanderPauseMax = 3.f;
	LoseInterestDelay = 4.f;
	HearingRange = 2400.f;
	InvestigateTimeout = 10.f;

	// Görüş algısı varsayılanları (BP'de yaratık başına ayarlanabilir; BeginPlay'de yeniden uygulanır)
	SightRadius = 1400.f;
	LoseSightRadius = 1800.f;
	PeripheralVisionAngle = 75.f;

	State = ECreatureAIState::Wandering;
	Creature = nullptr;
	TargetPlayer = nullptr;
	LostSightTime = 0.f;
	NextWanderTime = 0.f;
	InvestigateStartTime = 0.f;

	// Görüş algısı tamamen C++'ta kurulur; tasarımcının BP'de perception ayarlamasına gerek yok.
	// Değerler cartoony korku dengesi için başlangıç tahmini — oynanış testinde ayarlanacak.
	SetPerceptionComponent(*CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("PerceptionComp")));

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = SightRadius;
	SightConfig->LoseSightRadius = LoseSightRadius; // Görüşten çıkma yarıçapı görüşe girmeden büyük: sınırda titreme (flip-flop) olmasın
	SightConfig->PeripheralVisionAngleDegrees = PeripheralVisionAngle;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;

	// İşitme algısı: gürültü motorunun (UParanormalNoiseEmitter -> ReportNoiseEvent) muhatabı.
	// Oyunun "sessizlik" teması buradan işler: her ses, yaratığı sesin KONUMUNA çeker.
	HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
	HearingConfig->HearingRange = HearingRange;
	HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
	HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;

	GetPerceptionComponent()->ConfigureSense(*SightConfig);
	GetPerceptionComponent()->ConfigureSense(*HearingConfig);
	// Görüş baskın duyu kalır: ses sadece "oraya bak" der, görüş "onu kovala" der
	GetPerceptionComponent()->SetDominantSense(SightConfig->GetSenseImplementation());
}

void ACreatureAIController::BeginPlay()
{
	Super::BeginPlay();

	// Algı config'i constructor'da kuruldu ama BP default'unda değerler değiştirilmiş olabilir;
	// güncel UPROPERTY değerleriyle yeniden uygula ki BP ayarları (kütüphane yaratığı vb.) etki etsin.
	if (SightConfig && HearingConfig && GetPerceptionComponent())
	{
		SightConfig->SightRadius = SightRadius;
		SightConfig->LoseSightRadius = LoseSightRadius;
		SightConfig->PeripheralVisionAngleDegrees = PeripheralVisionAngle;
		HearingConfig->HearingRange = HearingRange;

		GetPerceptionComponent()->ConfigureSense(*SightConfig);
		GetPerceptionComponent()->ConfigureSense(*HearingConfig);

		// Runtime'da (BeginPlay dahil) değiştirilen sense config'i ancak listener güncellemesi
		// istenirse algı sistemine işler; bu çağrı olmadan yeniden-config sessizce askıda kalabilir.
		GetPerceptionComponent()->RequestStimuliListenerUpdate();
	}
}

void ACreatureAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Creature = Cast<AParanormalCreature>(InPawn);

	if (GetPerceptionComponent())
	{
		GetPerceptionComponent()->OnTargetPerceptionUpdated.AddDynamic(this, &ACreatureAIController::OnTargetPerceptionUpdated);
	}
}

void ACreatureAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// AI yalnızca sunucuda çalışır (client'larda controller zaten spawn olmaz ama emniyet kemeri)
	if (!HasAuthority() || !Creature || Creature->IsBanished())
	{
		return;
	}

	// Stunluyken FSM tamamen duraklar: hareketi bir kez durdur, karar verme. Stun bitince
	// (EndStun / bind serbest bırakma) State korunduğu için kaldığı yerden devam eder.
	if (Creature->IsStunned())
	{
		if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			StopMovement();
		}
		return;
	}

	// Bir eşyayı ele geçirmişken (possession) gövde gizli/kapalıdır: FSM tamamen duraklar.
	// Kontrol tamamen eşyaya (UPossessableComponent) geçmiştir; possession bitince gövde geri
	// gelir ve State korunduğu için kaldığı yerden devam eder.
	if (Creature->IsPossessing())
	{
		return;
	}

	switch (State)
	{
	case ECreatureAIState::Wandering:
		TickWandering();
		break;
	case ECreatureAIState::Chasing:
		TickChasing();
		break;
	case ECreatureAIState::Investigating:
		TickInvestigating();
		break;
	default:
		break;
	}
}

void ACreatureAIController::TickWandering()
{
	// Hâlâ yürüyorsa veya mola bitmemişse bekle
	if (GetMoveStatus() != EPathFollowingStatus::Idle || GetWorld()->GetTimeSeconds() < NextWanderTime)
	{
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return;
	}

	FNavLocation RandomPoint;
	if (NavSys->GetRandomReachablePointInRadius(Creature->GetActorLocation(), WanderRadius, RandomPoint))
	{
		MoveToLocation(RandomPoint.Location);
		NextWanderTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(WanderPauseMin, WanderPauseMax);
	}
}

void ACreatureAIController::TickChasing()
{
	if (!IsTargetValid())
	{
		ClearTarget();
		return;
	}

	// Görüş kaybedildiyse ve sabır süresi dolduysa pes et
	if (LostSightTime > 0.f && GetWorld()->GetTimeSeconds() - LostSightTime > LoseInterestDelay)
	{
		ClearTarget();
		return;
	}

	const float Distance = FVector::Dist(Creature->GetActorLocation(), TargetPlayer->GetActorLocation());

	if (Distance <= Creature->AttackRange)
	{
		// Menzildeyiz: dur ve vur (cooldown/menzil toleransı PerformAttack'ın içinde)
		StopMovement();
		Creature->PerformAttack(TargetPlayer);
	}
	else
	{
		// AcceptanceRadius menzilin biraz İÇİ: tam sınırda durup "erişemiyorum" diye
		// kıvranmasın, emin mesafeye kadar sokulsun
		MoveToActor(TargetPlayer, Creature->AttackRange * 0.6f);
	}
}

bool ACreatureAIController::IsTargetValid() const
{
	if (!IsValid(TargetPlayer) || !TargetPlayer->GetController())
	{
		return false;
	}

	if (const AParanormalCharacter* PlayerChar = Cast<AParanormalCharacter>(TargetPlayer))
	{
		return !PlayerChar->IsDead();
	}

	return true;
}

void ACreatureAIController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	// --- İŞİTME: gürültü motorundan gelen ses olayları ---
	if (Stimulus.Type == UAISense::GetSenseID<UAISense_Hearing>())
	{
		// Görüş her zaman sesten önceliklidir: kovalarken duyulan seslerle dikkat dağılmaz
		if (!Stimulus.WasSuccessfullySensed() || State == ECreatureAIState::Chasing)
		{
			return;
		}

		// Kaynak oyuncu olmasa bile (sahipsiz çarpma, ileride: possessed TV) ses sestir;
		// yaratık her durumda sesin KONUMUNA bakmaya gider — Actor'a değil (wallhack yok)
		// GEÇİCİ TEŞHİS (görüş/işitme ayrımı doğrulanınca silinecek)
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Yellow, TEXT("[AI] SES duyuldu -> Investigating"));
		StartInvestigating(Stimulus.StimulusLocation);
		return;
	}

	// --- GÖRÜŞ: sadece yaşayan oyuncu karakterleriyle ilgileniyoruz (yaratıklar, eşyalar elenir) ---
	AParanormalCharacter* PlayerChar = Cast<AParanormalCharacter>(Actor);
	if (!PlayerChar || PlayerChar->IsDead())
	{
		return;
	}

	if (Stimulus.WasSuccessfullySensed())
	{
		// GEÇİCİ TEŞHİS (görüş algısı doğrulanınca silinecek)
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green, TEXT("[AI] GORUS: oyuncu goruldu -> Chasing"));
		// Görüldü: hedefle (zaten hedefse görüş tazelendi demektir)
		SetTarget(PlayerChar);
	}
	else if (Actor == TargetPlayer)
	{
		// Mevcut hedef görüşten çıktı: hemen unutma, sabır sayacını başlat (bkz. TickChasing)
		LostSightTime = GetWorld()->GetTimeSeconds();
	}
}

void ACreatureAIController::StartInvestigating(const FVector& NoiseLocation)
{
	State = ECreatureAIState::Investigating;
	TargetPlayer = nullptr;
	LostSightTime = 0.f;
	InvestigateStartTime = GetWorld()->GetTimeSeconds();

	// Sese CHASE hızıyla gidilir: "duydu, geliyor!" baskısı — panikleyip gürültü yapmanın
	// bedeli tasarım gereği ağırdır (gürültü = coin cezası + yaratık ayağına gelir)
	if (Creature)
	{
		Creature->SetChasing(true);
	}

	// AcceptanceRadius: sesin tam noktasına burnunu sokması gerekmez, yakınına varması yeter
	MoveToLocation(NoiseLocation, 100.f);
}

void ACreatureAIController::TickInvestigating()
{
	// Konuma varıldı / yol yok / emniyet süresi doldu: kimse yokmuş, dolaşmaya dön.
	// (Yolda oyuncu görülürse OnTargetPerceptionUpdated -> SetTarget zaten Chasing'e terfi ettirir.)
	const bool bArrivedOrFailed = GetMoveStatus() == EPathFollowingStatus::Idle;
	const bool bTimedOut = GetWorld()->GetTimeSeconds() - InvestigateStartTime > InvestigateTimeout;

	if (bArrivedOrFailed || bTimedOut)
	{
		ClearTarget();

		// Ses noktasında hemen yeni yürüyüşe çıkmasın; kısa bir "etrafına bakınma" molası versin
		NextWanderTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(WanderPauseMin, WanderPauseMax);
	}
}

void ACreatureAIController::NotifyDamagedBy(APawn* Attacker)
{
	if (!Attacker || (Creature && Creature->IsBanished()))
	{
		return;
	}

	// Saldıran görünmüyor olabilir (köşe arkasından fırlatma); yine de hedefle —
	// son bilinen konumuna gider, yolda görürse görüş devralır
	SetTarget(Attacker);
}

void ACreatureAIController::SetTarget(APawn* NewTarget)
{
	TargetPlayer = NewTarget;
	LostSightTime = 0.f;

	if (State != ECreatureAIState::Chasing)
	{
		State = ECreatureAIState::Chasing;
		if (Creature)
		{
			Creature->SetChasing(true);
		}
	}
}

void ACreatureAIController::ClearTarget()
{
	TargetPlayer = nullptr;
	LostSightTime = 0.f;
	State = ECreatureAIState::Wandering;
	// Hemen yeni dolaşma hedefi seçilebilsin
	NextWanderTime = 0.f;

	if (Creature)
	{
		Creature->SetChasing(false);
	}
}
