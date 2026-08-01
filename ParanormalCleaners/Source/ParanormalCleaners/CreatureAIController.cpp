// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAIController.h"
#include "ParanormalCreature.h"
#include "ParanormalCharacter.h"
#include "PossessableComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Engine/Engine.h"

// Boş/başarısız possession denemesinden sonra yeniden denemeden önce beklenen süre (sn).
// Kısa tutulur: sprint ayak sesi 0.7sn'de bir gelir; her ses olayında zar atılırsa PossessChance
// fiilen %100'e yaklaşır — retry bekleme bu spam'i keser (tunable yapmaya değmeyecek iç detay).
static constexpr float PossessRetryDelay = 5.f;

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

	// Taktik possession (pusu): varsayılan KAPALI — possession'lı yaratık profili BP'de açar
	bUsePossessionTactic = false;
	PossessSearchRadius = 2000.f;
	PossessCooldown = 45.f;
	PossessChance = 0.35f;

	// Kaçış (Weakened huyu): varsayılan KAPALI — korkak profil BP'de açar
	bFleeWhenWeakened = false;
	FleeTriggerRange = 900.f;
	FleeDistance = 2500.f;

	State = ECreatureAIState::Wandering;
	Creature = nullptr;
	TargetPlayer = nullptr;
	LostSightTime = 0.f;
	NextWanderTime = 0.f;
	InvestigateStartTime = 0.f;

	LastNoiseLocation = FVector::ZeroVector;
	bHasNoiseMemory = false;
	NextPossessAllowedTime = 0.f;
	bWasPossessingLastTick = false;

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
		bWasPossessingLastTick = true;
		return;
	}

	// Possession az önce bitti (normal süre bitişi VEYA kap kırılıp kaçış): bayat hafızayı temizle
	if (bWasPossessingLastTick)
	{
		bWasPossessingLastTick = false;
		HandlePossessionJustEnded();
	}

	// --- ÖNCELİK SEÇİCİ (davranış ağacının kökü) ---
	// 1. dal: KAÇIŞ — savaş dahil her şeyi ezer. Koşul her Tick yeniden değerlendirilir:
	// Weakened'a düşen yaratık kovalamanın ortasında bile kaçışa döner; tehdit uzaklaşınca
	// (histerezisli) kaçış düşer ve Wandering'e dönülür. 2-5. dallar (savaş/pusu/araştırma/
	// dolaşma) mevcut State + algı olayları üzerinden switch'te akar.
	if (ShouldFlee())
	{
		if (State != ECreatureAIState::Fleeing)
		{
			StartFleeing();
		}
	}
	else if (State == ECreatureAIState::Fleeing)
	{
		// Kaçış koşulu düştü (tehdit uzaklaştı / durum değişti): dolaşmaya dön
		ClearTarget();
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
	case ECreatureAIState::Fleeing:
		TickFleeing();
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
		// Görüş her zaman sesten önceliklidir: kovalarken duyulan seslerle dikkat dağılmaz.
		// Kaçarken de sese dönülmez — kaçış dalı ağacın en öncelikli dalıdır.
		if (!Stimulus.WasSuccessfullySensed() || State == ECreatureAIState::Chasing || State == ECreatureAIState::Fleeing)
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
	// Ses hafızasına yaz ("blackboard"): araştırma dalı bu konuma gider, bitişte temizlenir
	LastNoiseLocation = NoiseLocation;
	bHasNoiseMemory = true;

	// PUSU DALI (taktik possession): "sesi DUYDU ama henüz GÖRMEDİ" anı tam da budur.
	// Zar tutarsa (PossessChance, cooldown'a tabi) sese yürümek yerine yakın bir eşyaya girip
	// bekler — oyuncu gürültü yaptığı yere gelince eşya üstüne savrulur. Başarılıysa FSM bir
	// sonraki Tick'te IsPossessing kapısıyla kendiliğinden duraklar; buradan devam etmeyiz.
	if (TryTacticalPossession(/*bIgnoreChance=*/false))
	{
		return;
	}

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
		// Ses hafızası tüketildi: konuma varıldı/ulaşılamadı, artık bayat
		bHasNoiseMemory = false;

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
	// Kaçış savaştan önceliklidir: kaçan yaratık oyuncu görse de VURULSA da (NotifyDamagedBy)
	// hedeflemeye geçmez, kaçmaya devam eder. Kaçış düşünce (Tick'teki seçici) normal akış döner.
	if (State == ECreatureAIState::Fleeing)
	{
		return;
	}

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

// --- KAÇIŞ DALI (Weakened huyu) ---

bool ACreatureAIController::ShouldFlee() const
{
	if (!bFleeWhenWeakened || !Creature || Creature->GetCreatureState() != ECreatureState::Weakened)
	{
		return false;
	}

	const AParanormalCharacter* Threat = FindNearestLivingPlayer();
	if (!Threat)
	{
		return false;
	}

	// Histerezis: kaçış başladıysa tetik menzilinin 1.5 katına çıkana kadar sürer —
	// sınırda "kaç / kaçma" flip-flop'u olmasın (Sight/LoseSight çiftindeki desen)
	const float Range = (State == ECreatureAIState::Fleeing) ? FleeTriggerRange * 1.5f : FleeTriggerRange;
	return FVector::Dist(Creature->GetActorLocation(), Threat->GetActorLocation()) < Range;
}

void ACreatureAIController::StartFleeing()
{
	State = ECreatureAIState::Fleeing;
	TargetPlayer = nullptr;
	LostSightTime = 0.f;
	bHasNoiseMemory = false;

	// Kaçış panik hızıyla: chase hız profili kullanılır ("korkak ama hızlı")
	Creature->SetChasing(true);

	// GEÇİCİ TEŞHİS (kaçış huyu doğrulanınca silinecek)
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Magenta, TEXT("[AI] KACIS: yaratik Weakened + oyuncu yakin -> kaciyor"));

	// Önce saklanmayı dene: yakın bir eşya varsa içine girer ("zayıflayınca TV'ye kaçtı").
	// Zar atılmaz (çaresizlik anı) ama cooldown geçerlidir. Başarılıysa FSM kapıda duraklar.
	if (TryTacticalPossession(/*bIgnoreChance=*/true))
	{
		return;
	}

	// Saklanacak eşya yok: süren hareket emrini kes (kovalamadan geliyorsak OYUNCUYA DOĞRU
	// yürüyor olabiliriz) ve hemen ilk kaçış noktasına koş
	StopMovement();
	TickFleeing();
}

void ACreatureAIController::TickFleeing()
{
	// Mevcut kaçış yürüyüşü sürüyorsa yeni nokta seçme
	if (GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		return;
	}

	const AParanormalCharacter* Threat = FindNearestLivingPlayer();
	if (!Threat)
	{
		// Tehdit kalmadıysa Tick'teki seçici zaten kaçışı düşürecek
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return;
	}

	// FleeDistance yarıçapında rastgele erişilebilir noktalar örnekle, tehdide EN UZAK olana koş.
	// Yön hesabıyla tek nokta projelemek dar koridorlarda (gemi altı) başarısız olur; örnekleme
	// her navmesh'te geçerli nokta bulur ve doğal olarak "oyuncudan öteye" seçer.
	FVector BestPoint = FVector::ZeroVector;
	float BestDistSq = -1.f;
	for (int32 i = 0; i < 8; ++i)
	{
		FNavLocation Sample;
		if (NavSys->GetRandomReachablePointInRadius(Creature->GetActorLocation(), FleeDistance, Sample))
		{
			const float DistSq = FVector::DistSquared(Sample.Location, Threat->GetActorLocation());
			if (DistSq > BestDistSq)
			{
				BestDistSq = DistSq;
				BestPoint = Sample.Location;
			}
		}
	}

	if (BestDistSq > 0.f)
	{
		MoveToLocation(BestPoint);
	}
}

// --- TAKTİK POSSESSION (pusu / saklanma) ---

bool ACreatureAIController::TryTacticalPossession(bool bIgnoreChance)
{
	if (!bUsePossessionTactic || !Creature)
	{
		return false;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextPossessAllowedTime)
	{
		return false;
	}

	// Pusu zarı (kaçış saklanmasında atlanır). Tutmazsa kısa retry: art arda gelen ses olayları
	// (sprint ayak sesi 0.7sn'de bir) her seferinde zar atıp olasılığı fiilen %100 yapmasın.
	if (!bIgnoreChance && FMath::FRand() > PossessChance)
	{
		NextPossessAllowedTime = Now + PossessRetryDelay;
		return false;
	}

	// AI lane sözleşmesi: aday bul -> ele -> başlat (bkz. YARATIK_AI_LANE_REHBERI §4)
	UPossessableComponent* Candidate = UPossessableComponent::FindNearestPossessable(Creature, PossessSearchRadius);
	if (!Candidate || !Candidate->CanBePossessed() || !Candidate->ServerStartPossession(Creature))
	{
		NextPossessAllowedTime = Now + PossessRetryDelay;
		return false;
	}

	// Başarılı: uzun cooldown başlat, süren hareket emrini kes (gövde zaten gizlenip duracak)
	NextPossessAllowedTime = Now + PossessCooldown;
	StopMovement();

	// GEÇİCİ TEŞHİS (possession tetikleme doğrulanınca silinecek)
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Cyan, FString::Printf(TEXT("[AI] PUSU/SAKLANMA: yaratik esyaya girdi (%s)"), *Candidate->GetOwner()->GetName()));

	return true;
}

void ACreatureAIController::HandlePossessionJustEnded()
{
	// Possession sırasında dünya değişti; ses hafızası kesin bayat
	bHasNoiseMemory = false;

	// Yaratık uzakta belirdiyse (kap kırılıp kaçış) eski hedefe "ışınlanmış gibi" beeline atmasın:
	// hedef görüş-kaybı yarıçapından uzaksa unut. Yakında belirdiyse (normal süre bitişi) hedef
	// korunur — eşyanın dibinde bekleyen oyuncuya maddeleşip saldırması istenen dramatik an.
	if (TargetPlayer && Creature &&
		FVector::Dist(Creature->GetActorLocation(), TargetPlayer->GetActorLocation()) > LoseSightRadius)
	{
		ClearTarget();
	}
	else if (State == ECreatureAIState::Investigating)
	{
		// Araştırdığı ses noktası da anlamını yitirdi
		ClearTarget();
	}
}

AParanormalCharacter* ACreatureAIController::FindNearestLivingPlayer() const
{
	if (!Creature)
	{
		return nullptr;
	}

	TArray<AActor*> Players;
	UGameplayStatics::GetAllActorsOfClass(this, AParanormalCharacter::StaticClass(), Players);

	AParanormalCharacter* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	const FVector Origin = Creature->GetActorLocation();

	for (AActor* Actor : Players)
	{
		AParanormalCharacter* PlayerChar = Cast<AParanormalCharacter>(Actor);
		if (!PlayerChar || PlayerChar->IsDead())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Origin, Actor->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = PlayerChar;
		}
	}

	return Best;
}
