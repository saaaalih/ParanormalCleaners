// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InteractableItem.h"
#include "IInteractable.h"
#include "ThrowableComponent.h"
#include "MeleeComponent.h"
#include "ParanormalNoiseEmitter.h"
#include "ParanormalGameMode.h"
#include "ParanormalGameState.h"
#include "HealthComponent.h"
#include "StaminaComponent.h"
#include "PlayerHealthBarWidget.h"
#include "HeadAnimationComponent.h"
#include "CharacterAnimationComponent.h"
#include "PlayerHeadTypes.h"
#include "ParanormalGameInstance.h"
#include "ParanormalPlayerState.h"
#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"

// Sets default values
AParanormalCharacter::AParanormalCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// Enable replication
	bReplicates = true;

	// Create CameraComponent — gerçek FPS: kapsüle göz hizasında bağlı, pitch/yaw'ı controller'dan alır.
	// BaseEyeHeight yerine sabit offset kullanıyoruz; mesh/iskelet kesinleşince kafa socket'ine taşınabilir.
	CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComp"));
	CameraComp->SetupAttachment(RootComponent);
	CameraComp->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	CameraComp->bUsePawnControlRotation = true;

	// Can/hasar/ölüm bu component'te toplandı (bkz. UHealthComponent). MaxHealth'i ayarlamak
	// için BP'de Components > HealthComp > Details.
	HealthComp = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComp"));

	// Sprint enerjisi (bkz. UStaminaComponent). Harcama/dolum oranları component'te ayarlanır.
	StaminaComp = CreateDefaultSubobject<UStaminaComponent>(TEXT("StaminaComp"));

	// Yaratığın görüş algısına AÇIK kayıt (bkz. header'daki açıklama): pawn otomatik kayıt
	// varsayımına güvenilmez, oyuncu kendini sight kaynağı olarak bildirir.
	StimuliSourceComp = CreateDefaultSubobject<UAIPerceptionStimuliSourceComponent>(TEXT("StimuliSourceComp"));
	StimuliSourceComp->RegisterForSense(UAISense_Sight::StaticClass());
	StimuliSourceComp->RegisterWithPerceptionSystem();

	// Initialize properties
	CurrentItem = nullptr;
	InteractRange = 250.f;
	PickupTraceRadius = 18.f;

	WalkSpeed = 400.f;
	SprintSpeed = 680.f;
	bIsSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// Gürültü kancaları (bkz. UParanormalNoiseEmitter): koşmak duyulur, bırakmak neredeyse sessiz
	SprintNoiseLoudness = 1.f;
	SprintNoiseInterval = 0.7f;
	DropNoiseLoudness = 0.3f;
	LastSprintNoiseTime = -100.f;

	// ACharacter'ın yerleşik (zaten replike) crouch sistemini aç
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;

	// Sunucu tarafı melee/aim hesaplarının kameramızla aynı yükseklikten yapılması için
	BaseEyeHeight = 64.f;

	// Değişebilir kafa (bkz. UHeadAnimationComponent): kafa modelleri gövde mesh'ine
	// değil iskeletin kafa soketine takılır, seçim PlayerState üzerinden replike olur.
	HeadAnimComp = CreateDefaultSubobject<UHeadAnimationComponent>(TEXT("HeadAnimComp"));
	HeadAttachSocket = TEXT("KafaSoketi");

	// Gövdenin prosedürel yürüyüşü; ayarları BP'de Components > BodyAnimComp altında
	BodyAnimComp = CreateDefaultSubobject<UCharacterAnimationComponent>(TEXT("BodyAnimComp"));

	// Can barı: varsayılan, koddan kurulan minimalist widget. WBP atamak ZORUNLU değil;
	// görünümü özelleştirmek isteyen BP alt sınıfını buraya atar (bkz. PlayerHealthBarWidget.h)
	HealthBarWidgetClass = UPlayerHealthBarWidget::StaticClass();
	HealthBarWidget = nullptr;
}

// Called when the game starts or when spawned
void AParanormalCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Can event'lerine bağlan: UI kancası (OnHealthChanged) ve ölüm politikası (HandleDeath).
	// Tüm makinelerde bağlanır — hem sunucu hem client'ta ceset/ragdoll ve bar senkron kalsın.
	if (HealthComp)
	{
		HealthComp->OnHealthChanged.AddDynamic(this, &AParanormalCharacter::HandleHealthChanged);
		HealthComp->OnDeath.AddDynamic(this, &AParanormalCharacter::HandleDeath);

		// Dost ateşi muhasebesi: OnDamaged zaten yalnızca sunucuda tetiklenir, bağ da sunucuda kurulur
		if (HasAuthority())
		{
			HealthComp->OnDamaged.AddDynamic(this, &AParanormalCharacter::HandleDamagedForLedger);
		}
	}

	// Enerji tükenme politikası: delegate zaten yalnızca sunucuda tetiklenir, bağ da sunucuda kurulur
	if (StaminaComp && HasAuthority())
	{
		StaminaComp->OnStaminaDepleted.AddDynamic(this, &AParanormalCharacter::HandleStaminaDepleted);
	}

	// Input Mapping Context sadece bu pawn'ı yerel olarak kontrol eden client'ta eklenir
	if (IsLocallyControlled())
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
			{
				if (DefaultMappingContext)
				{
					Subsystem->AddMappingContext(DefaultMappingContext, 0);
				}

				if (MouseLookMappingContext)
				{
					Subsystem->AddMappingContext(MouseLookMappingContext, 1);
				}
			}
		}
	}

	// Can barı UI'ı — yalnızca yerel oyuncuda. Client'ta possession henüz gelmediyse
	// burada kurulamaz; o durumda PawnClientRestart devralır (çift kurulum korumalı).
	CreateHealthBarWidget();

	// Kafa. SIRA ÖNEMLİ: önce kendi seçimimizi bildir, sonra PlayerState'tekini uygula.
	// Ters sırada seçim daha PlayerState'e yazılmadan ApplySelectedHead(None) çağrılır;
	// varsayılan kafa kurulup hemen sökülür ve doğrusu kurulur — host'ta boşuna iş,
	// client'ta bir karelik YANLIŞ KAFA (onu ekipteki herkes görür).
	// İkisi de tekrar çağrıya dayanıklıdır; PawnClientRestart / OnRep_PlayerState
	// hangi sırada gelirse gelsin sonuç değişmez.
	PushLocalHeadSelection();

	if (const AParanormalPlayerState* PS = GetPlayerState<AParanormalPlayerState>())
	{
		ApplySelectedHead(PS->HeadId);
	}
}

void AParanormalCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	// EMNİYET KEMERİ: ana menü UI moduna geçerken UGameViewportClient'ta
	// SetIgnoreInput(true) bırakır ve o viewport client harita geçişinde YOK OLMAZ
	// (yok olan PlayerController'dır). Menü kendi çıkışında bunu geri alıyor
	// (UMainMenuWidget::RestoreGameInput) ama pawn'ı devraldığımız an garantiye almak
	// bedava: nereden gelirsek gelelim oyun input'u bizde olsun.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}

	// Possession client'a ulaştığında (BeginPlay'den önce ya da sonra) bar garanti kurulur
	CreateHealthBarWidget();

	// Aynı garanti kafa için de geçerli
	PushLocalHeadSelection();
}

void AParanormalCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Sunucuda: PlayerState artık bu pawn'a bağlı, kayıtlı kafa seçimi uygulanabilir.
	// (Client'ta karşılığı OnRep_PlayerState'tir.)
	if (AParanormalPlayerState* PS = GetPlayerState<AParanormalPlayerState>())
	{
		PS->ApplyHeadToPawn();
	}
}

void AParanormalCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Client'ta kafa seçimi ANCAK PlayerState geldiğinde bilinebilir. Uzaktaki
	// oyuncuların kafası pratikte hep buradan doğar.
	if (const AParanormalPlayerState* PS = GetPlayerState<AParanormalPlayerState>())
	{
		ApplySelectedHead(PS->HeadId);
	}

	PushLocalHeadSelection();
}

void AParanormalCharacter::ApplySelectedHead(FName HeadId)
{
	if (!HeadAnimComp || !GetMesh())
	{
		return;
	}

	UParanormalGameInstance* GI = UParanormalGameInstance::Get(this);
	UPlayerHeadDataAsset* Data = GI ? GI->GetHeadData() : nullptr;
	if (!Data)
	{
		// Kafa listesi yok: oyun oynanabilir kalır ama karakter kafasız doğar.
		// Sessizce geçmek yerine SEBEBİNİ söyle — bu iki kurulum hatasının en sık olanı.
		UE_LOG(LogTemp, Warning, TEXT("[Kafa] Kafa listesi bulunamadi. %s"),
			GI ? TEXT("GameInstance var ama HeadDataAsset atanmamis (DefaultGame.ini veya BP GameInstance).")
			   : TEXT("GameInstance sinifi ParanormalGameInstance degil (Project Settings > Maps & Modes)."));
		return;
	}

	// Seçim PlayerState'e henüz yazılmadıysa (client'ta replikasyon yolda) ama pawn
	// BİZİMSE, seçimi zaten yerel olarak biliyoruz: varsayılana düşüp bir kare yanlış
	// kafa göstermenin anlamı yok. Uzaktaki pawn'larda varsayılana düşmek DOĞRU
	// davranıştır — kafasız oyuncu doğmasın.
	if (HeadId.IsNone() && IsLocallyControlled())
	{
		HeadId = GI->GetSelectedHeadId();
	}

	const FHeadDefinition* HeadDef = Data->FindHead(HeadId);
	if (!HeadDef)
	{
		HeadDef = Data->FindHead(Data->GetDefaultHeadId());
	}

	if (!HeadDef)
	{
		return;
	}

	// Aynı kafa yeniden gelirse mesh'leri boşuna söküp kurma (OnRep + BeginPlay +
	// PossessedBy üçü de aynı kafayı isteyebilir)
	if (HeadAnimComp->GetCurrentHeadId() == HeadDef->HeadId)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Kafa] '%s' kafasi '%s' soketine takiliyor."),
		*HeadDef->HeadId.ToString(), *HeadAttachSocket.ToString());

	HeadAnimComp->ApplyHead(*HeadDef, GetMesh(), HeadAttachSocket);
}

void AParanormalCharacter::PushLocalHeadSelection()
{
	// Yalnızca kendi pawn'ımız için ve yalnızca seçimi bilen makinede anlamlı
	if (!IsLocallyControlled())
	{
		return;
	}

	AParanormalPlayerState* PS = GetPlayerState<AParanormalPlayerState>();
	UParanormalGameInstance* GI = UParanormalGameInstance::Get(this);
	if (!PS || !GI)
	{
		return;
	}

	const FName Desired = GI->GetSelectedHeadId();
	if (Desired.IsNone() || PS->HeadId == Desired)
	{
		return;
	}

	if (HasAuthority())
	{
		// Host/standalone: RPC'ye gerek yok, doğrudan otorite yolundan geç
		PS->SetHeadId(Desired);
	}
	else
	{
		PS->ServerSetHeadId(Desired);
	}
}

void AParanormalCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Pawn her ne sebeple kalkarsa kalksın (level geçişi, ceset lifespan'ı, Destroy)
	// bar ekranda öksüz kalmasın
	RemoveHealthBarWidget();

	Super::EndPlay(EndPlayReason);
}

void AParanormalCharacter::CreateHealthBarWidget()
{
	// Çift kurulum koruması: BeginPlay + PawnClientRestart ikisi de çağırır, bar TEK olur
	if (HealthBarWidget || !HealthBarWidgetClass || !HealthComp)
	{
		return;
	}

	// UI kişiseldir: yalnızca bu pawn'ı YEREL kontrol eden PlayerController'da kurulur.
	// Dedicated server'da ve diğer oyuncuların makinelerinde bu koşul asla sağlanmaz.
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	HealthBarWidget = CreateWidget<UPlayerHealthBarWidget>(PC, HealthBarWidgetClass);
	if (HealthBarWidget)
	{
		// ZOrder 0: bar en altta kalsın, ileride gelecek görev/fatura UI'ları üstüne binebilsin
		HealthBarWidget->AddToViewport(0);
		HealthBarWidget->InitializeHealthBar(HealthComp);
		HealthBarWidget->InitializeStaminaBar(StaminaComp);
	}
}

void AParanormalCharacter::RemoveHealthBarWidget()
{
	if (HealthBarWidget)
	{
		// RemoveFromParent -> NativeDestruct -> delegate bağı widget tarafında çözülür
		HealthBarWidget->RemoveFromParent();
		HealthBarWidget = nullptr;
	}
}

// Called every frame
void AParanormalCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Koşu ayak sesleri (yalnızca sunucu — gürültü motoru zaten client'ta yok sayar ama boşuna
	// çağrı yapmayalım). Hız eşiği: sprint tuşu basılı ama duvara yaslanmış oyuncu ses üretmez.
	if (HasAuthority() && bIsSprinting && !IsDead()
		&& GetVelocity().SizeSquared() > FMath::Square(WalkSpeed)
		&& GetWorld()->GetTimeSeconds() - LastSprintNoiseTime >= SprintNoiseInterval)
	{
		LastSprintNoiseTime = GetWorld()->GetTimeSeconds();
		UParanormalNoiseEmitter::EmitNoise(this, this, GetActorLocation(), SprintNoiseLoudness, this);
	}

	// Enerji harcama beslemesi (yalnızca sunucu): ayak sesiyle AYNI eşik — sprint tuşu
	// basılı ama yerinden kımıldamayan oyuncu ses de üretmez, enerji de yakmaz.
	if (HasAuthority() && StaminaComp)
	{
		StaminaComp->SetDraining(bIsSprinting && !IsDead()
			&& GetVelocity().SizeSquared() > FMath::Square(WalkSpeed));
	}

	// Yerel his: enerji bittiği karede owning client hızını BEKLEMEDEN düşürür
	// (sunucunun otoriter kesişi HandleStaminaDepleted'te; bu sadece ping gizler)
	if (IsLocallyControlled() && bIsSprinting && StaminaComp && StaminaComp->GetStamina() <= 0.f)
	{
		SetSprinting(false);
	}
}

// Called to bind functionality to input
void AParanormalCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AParanormalCharacter::Move);
		}

		if (LookAction)
		{
			EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AParanormalCharacter::Look);
		}

		// Fareye özel bakış aksiyonu ayrı tanımlandıysa aynı Look fonksiyonuna bağla
		if (MouseLookAction)
		{
			EnhancedInput->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AParanormalCharacter::Look);
		}

		if (JumpAction)
		{
			EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
			EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		}

		if (InteractAction)
		{
			EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AParanormalCharacter::TryPickup);
		}

		if (ThrowAction)
		{
			EnhancedInput->BindAction(ThrowAction, ETriggerEvent::Started, this, &AParanormalCharacter::ThrowItem);
		}

		if (UseAction)
		{
			EnhancedInput->BindAction(UseAction, ETriggerEvent::Started, this, &AParanormalCharacter::UseItem);
		}

		if (MeleeAction)
		{
			EnhancedInput->BindAction(MeleeAction, ETriggerEvent::Started, this, &AParanormalCharacter::MeleeItem);
		}

		if (DropAction)
		{
			EnhancedInput->BindAction(DropAction, ETriggerEvent::Started, this, &AParanormalCharacter::DropItem);
		}

		if (SprintAction)
		{
			EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &AParanormalCharacter::StartSprint);
			EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &AParanormalCharacter::StopSprint);
		}

		if (CrouchAction)
		{
			EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &AParanormalCharacter::HandleCrouchPressed);
			EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AParanormalCharacter::HandleCrouchReleased);
		}
	}
}

void AParanormalCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller)
	{
		const FRotator YawRotation(0, Controller->GetControlRotation().Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void AParanormalCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void AParanormalCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AParanormalCharacter, CurrentItem);
	DOREPLIFETIME(AParanormalCharacter, bIsSprinting);
}

bool AParanormalCharacter::IsDead() const
{
	return HealthComp && HealthComp->IsDead();
}

void AParanormalCharacter::HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue)
{
	// C++ delegate'ini BP kancasına köprüle: mevcut can barı Blueprint'iniz değişmeden çalışır
	OnHealthChanged(NewHealth, MaxHealthValue);
}

void AParanormalCharacter::HandleDamagedForLedger(UHealthComponent* HC, float Damage, AController* InstigatedBy, AActor* DamageCauser)
{
	// Dost ateşi tespiti: vuran bir PLAYER controller ve kendim değilim -> faturaya işlensin.
	// Yaratık saldırıları (AI controller) dost ateşi değildir, elenir.
	if (!HasAuthority() || !InstigatedBy || InstigatedBy == GetController())
	{
		return;
	}

	if (!Cast<APlayerController>(InstigatedBy))
	{
		return;
	}

	if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
	{
		GS->NotifyFriendlyFire(this, InstigatedBy, Damage);
	}
}

void AParanormalCharacter::HandleDeath(UHealthComponent* HC, AController* Killer)
{
	// --- TÜM makinelerde: görsel ölüm ---
	ApplyDeathVisuals();
	OnDeath();

	// Can barı ölümle birlikte iner (ceset 15 sn sahnede kalıyor; boş bar o süre ekranda
	// asılı kalmasın). Respawn'da yeni pawn kendi barını sıfırdan kurar.
	RemoveHealthBarWidget();

	// --- Yalnızca sunucuda: ölüm politikası ---
	if (!HasAuthority())
	{
		return;
	}

	// Ceset koşarak gitmesin: sprint durumunu sıfırla (replike olduğu için client'lar da düzelir)
	bIsSprinting = false;
	ApplySprintSpeed();

	// Eldeki eşya yere düşsün (ceset eşyayı mezara götürmesin)
	if (CurrentItem)
	{
		CurrentItem->Drop();
		CurrentItem = nullptr;
	}

	// GameState'e global "oyuncu öldü" bildirimi (görev sistemi / başarısızlık kontrolü buna bağlanır)
	if (AParanormalGameState* GS = GetWorld()->GetGameState<AParanormalGameState>())
	{
		GS->NotifyPlayerDied(this);
	}

	// GameMode'a haber VERMEDEN ÖNCE controller referansını al: DetachFromControllerPendingDestroy
	// sonrasında GetController() null döner
	AController* DeadController = GetController();

	// Ceset pawn'ı controller'dan ayır ki RestartPlayer yeni pawn spawn edebilsin;
	// ceset bir süre sahnede kalıp sonra temizlenir
	DetachFromControllerPendingDestroy();
	SetLifeSpan(15.f);

	if (AParanormalGameMode* GM = GetWorld()->GetAuthGameMode<AParanormalGameMode>())
	{
		GM->HandlePlayerDeath(DeadController);
	}
}

void AParanormalCharacter::ApplyDeathVisuals()
{
	// Kapsül collision'ı kapat (ceset yol kapatmasın), hareketi durdur
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (GetCharacterMovement())
	{
		GetCharacterMovement()->DisableMovement();
	}

	// Ragdoll: absürt fizik temasına uygun olarak ceset tamamen fiziğe teslim
	if (GetMesh())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}
}

void AParanormalCharacter::PickupItem(AInteractableItem* Item)
{
	if (IsDead() || !Item || Item->bIsPickedUp) return;

	// Client ise girdi boşa gitmesin: işlemi sunucuya devret
	if (!HasAuthority())
	{
		ServerTryPickup(Item);
		return;
	}

	if (CurrentItem)
	{
		CurrentItem->Drop();
	}

	CurrentItem = Item;
	CurrentItem->Interact(this); // Interact içinde bIsPickedUp = true ve Attach yapılıyor
}

void AParanormalCharacter::ThrowItem()
{
	if (IsDead()) return;

	// Client ise girdi boşa gitmesin: işlemi sunucuya devret
	if (!HasAuthority())
	{
		ServerThrowItem();
		return;
	}

	if (CurrentItem)
	{
		// CameraComp->GetForwardVector() DEĞİL: kamera rotasyonu sadece render eden makinede
		// (owning client) güncellenir; sunucuda pitch kaybolur ve client fırlatışları hep düz
		// giderdi. GetBaseAimRotation() ise replike edilen RemoteViewPitch'i içerir — her makinede doğru.
		const FVector ThrowDirection = GetBaseAimRotation().Vector();

		// FindComponentByClass: CurrentItem'ın somut C++ tipini hiç bilmeden, sadece "bu eşyada
		// ThrowableComponent var mı?" diye sorar. Component yoksa sessizce hiçbir şey olmaz.
		if (UThrowableComponent* ThrowableComp = CurrentItem->FindComponentByClass<UThrowableComponent>())
		{
			CurrentItem = nullptr;
			ThrowableComp->Throw(ThrowDirection); // Throw() içinde zaten Drop mantığı çalışıyor
		}
	}
}

void AParanormalCharacter::UseItem()
{
	if (IsDead()) return;

	// Client ise girdi boşa gitmesin: işlemi sunucuya devret
	if (!HasAuthority())
	{
		ServerUseItem();
		return;
	}

	if (CurrentItem)
	{
		// Tip bazlı Cast yerine genel Use() kancası: ileride eklenecek her yeni eşya tipi
		// karakter kodu değişmeden kendi Use() davranışını tanımlayabilir.
		CurrentItem->Use();
	}
}

void AParanormalCharacter::MeleeItem()
{
	if (IsDead()) return;

	// Client ise girdi boşa gitmesin: işlemi sunucuya devret
	if (!HasAuthority())
	{
		ServerMeleeItem();
		return;
	}

	if (CurrentItem)
	{
		// FindComponentByClass: CurrentItem'ın somut C++ tipini
		// hiç bilmeden, sadece "bu eşyada MeleeComponent var mı?" diye sorar.
		// Component yoksa (örn. sadece ThrowableComponent'li bir eşya) sessizce hiçbir şey olmaz.
		if (UMeleeComponent* MeleeComp = CurrentItem->FindComponentByClass<UMeleeComponent>())
		{
			// Kamera değil, sunucuda da doğru olan aim verisi kullanılır (bkz. ThrowItem'daki açıklama).
			// GetPawnViewLocation = ActorLocation + BaseEyeHeight; BaseEyeHeight kamerayla aynı (64).
			const FVector TraceStart = GetPawnViewLocation();
			const FVector TraceDirection = GetBaseAimRotation().Vector();

			MeleeComp->Swing(this, TraceStart, TraceDirection);
		}
	}
}

void AParanormalCharacter::DropItem()
{
	if (IsDead()) return;

	// Client ise girdi boşa gitmesin: işlemi sunucuya devret
	if (!HasAuthority())
	{
		ServerDropItem();
		return;
	}

	if (CurrentItem)
	{
		// Konumu Drop'tan önce yakala; küçük bir bırakma sesi yayılır (fırlatmanın sessiz alternatifi)
		const FVector DropLocation = CurrentItem->GetActorLocation();

		CurrentItem->Drop();
		CurrentItem = nullptr;

		UParanormalNoiseEmitter::EmitNoise(this, this, DropLocation, DropNoiseLoudness, this);
	}
}

void AParanormalCharacter::SetSprinting(bool bNewSprinting)
{
	if (IsDead() || bIsSprinting == bNewSprinting)
	{
		return;
	}

	bIsSprinting = bNewSprinting;

	// Lokal olarak ANINDA uygula: kendi makinende koşmaya başlamak için sunucu turu bekletmiyoruz
	// (bekletseydik her sprint basışında ping kadar gecikme hissedilirdi)
	ApplySprintSpeed();

	if (!HasAuthority())
	{
		ServerSetSprinting(bNewSprinting);
	}
}

void AParanormalCharacter::StartSprint()
{
	// Yerel ÖN kontrol (his): enerji yok/kilitliyken tuşa basmak hiç hız değiştirmesin.
	// Otorite yine sunucuda — ServerSetSprinting aynı kuralı bir daha doğrular.
	if (StaminaComp && !StaminaComp->CanSprint())
	{
		return;
	}

	SetSprinting(true);
}

void AParanormalCharacter::StopSprint()
{
	SetSprinting(false);
}

void AParanormalCharacter::HandleCrouchPressed()
{
	if (IsDead()) return;

	// ACharacter'ın yerleşik crouch'u: kapsül küçültme, hız düşürme ve replikasyon motorda hazır
	Crouch();
}

void AParanormalCharacter::HandleCrouchReleased()
{
	UnCrouch();
}

void AParanormalCharacter::ApplySprintSpeed()
{
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
	}
}

void AParanormalCharacter::OnRep_IsSprinting()
{
	ApplySprintSpeed();
}

void AParanormalCharacter::HandleStaminaDepleted(UStaminaComponent* SC)
{
	// Otoriter kesiş (yalnızca sunucuda tetiklenir): bIsSprinting=false replike olur,
	// tüm makineler hızı OnRep üzerinden senkronlar. Client'ın yerel Tick kesişi
	// yalnızca bu kararın ping'ini gizler.
	SetSprinting(false);
}

void AParanormalCharacter::TryPickup()
{
	if (IsDead() || !CameraComp) return;

	const FVector TraceStart = CameraComp->GetComponentLocation();
	const FVector TraceEnd = TraceStart + (CameraComp->GetForwardVector() * InteractRange);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (GetMesh())
	{
		QueryParams.AddIgnoredComponent(GetMesh());
	}
	if (GetCapsuleComponent())
	{
		QueryParams.AddIgnoredComponent(GetCapsuleComponent());
	}

	FHitResult HitResult;

	// Kalın küre süpürmesi (PickupTraceRadius > 0): küçük eşyaların tam üstüne nişan almak zor
	// olduğu için, yakınına bakmak yeter. 0 ise eski ince çizgi davranışına düşer.
	bool bHit;
	if (PickupTraceRadius > 0.f)
	{
		bHit = GetWorld()->SweepSingleByChannel(HitResult, TraceStart, TraceEnd, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(PickupTraceRadius), QueryParams);
	}
	else
	{
		bHit = GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_Visibility, QueryParams);
	}

	if (bHit)
	{
		AInteractableItem* HitItem = Cast<AInteractableItem>(HitResult.GetActor());
		if (HitItem && !HitItem->bIsPickedUp)
		{
			// Server RPC yetkiye bakılmaksızın çağrılabilir; sunucuda ise doğrudan lokal çalışır
			ServerTryPickup(HitItem);
		}
		else if (AActor* HitActor = HitResult.GetActor())
		{
			// Eşya değil ama IInteractable uygulayan bir hedef (ritüel yuvası, ileride kapı/kol):
			// ortak sözleşme üzerinden sunucuya devret. CanInteract client'ta ÖN elemedir
			// (boş yere RPC atılmasın); asıl doğrulama sunucuda tekrarlanır.
			if (HitActor->Implements<UInteractable>() && IInteractable::Execute_CanInteract(HitActor))
			{
				ServerInteract(HitActor);
			}
		}
	}
}

bool AParanormalCharacter::ServerInteract_Validate(AActor* Target)
{
	return true;
}

void AParanormalCharacter::ServerInteract_Implementation(AActor* Target)
{
	if (!Target || IsDead())
	{
		return;
	}

	// Sunucu tarafı menzil kontrolü (ServerTryPickup ile aynı tolerans mantığı)
	if (FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(InteractRange * 2.f))
	{
		return;
	}

	if (!Target->Implements<UInteractable>() || !IInteractable::Execute_CanInteract(Target))
	{
		return;
	}

	IInteractable::Execute_OnInteract(Target, this);
}

bool AParanormalCharacter::ServerTryPickup_Validate(AInteractableItem* Item)
{
	// Basit doğrulama; ileride mesafe/line-of-sight bazlı anti-cheat kontrolü eklenebilir
	return true;
}

void AParanormalCharacter::ServerTryPickup_Implementation(AInteractableItem* Item)
{
	// Sunucu tarafı menzil kontrolü: hileli/bozuk client sahnenin öbür ucundan eşya alamasın.
	// InteractRange'in 2 katı tolerans: gecikme + kamera-kapsül farkı meşru basışları düşürmesin.
	if (Item && FVector::DistSquared(Item->GetActorLocation(), GetActorLocation()) > FMath::Square(InteractRange * 2.f))
	{
		return;
	}

	PickupItem(Item);
}

bool AParanormalCharacter::ServerThrowItem_Validate()
{
	return true;
}

void AParanormalCharacter::ServerThrowItem_Implementation()
{
	ThrowItem();
}

bool AParanormalCharacter::ServerUseItem_Validate()
{
	return true;
}

void AParanormalCharacter::ServerUseItem_Implementation()
{
	UseItem();
}

bool AParanormalCharacter::ServerMeleeItem_Validate()
{
	return true;
}

void AParanormalCharacter::ServerMeleeItem_Implementation()
{
	MeleeItem();
}

bool AParanormalCharacter::ServerDropItem_Validate()
{
	return true;
}

void AParanormalCharacter::ServerDropItem_Implementation()
{
	DropItem();
}

bool AParanormalCharacter::ServerSetSprinting_Validate(bool bNewSprinting)
{
	return true;
}

void AParanormalCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	// Sunucu doğrulaması: client ön kontrolü atlatsa bile (hile/desync) enerjisiz
	// sprint isteği burada düşer — hız otoritesi replike bIsSprinting'te kalır
	if (bNewSprinting && StaminaComp && !StaminaComp->CanSprint())
	{
		return;
	}

	SetSprinting(bNewSprinting);
}
