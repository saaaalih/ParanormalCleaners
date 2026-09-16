// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ParanormalCharacter.generated.h"

class UCameraComponent;
class AInteractableItem;
class UInputMappingContext;
class UInputAction;
class UAIPerceptionStimuliSourceComponent;
class UPlayerHealthBarWidget;
class UStaminaComponent;
class UHeadAnimationComponent;
class UCharacterAnimationComponent;
struct FInputActionValue;

UCLASS()
class PARANORMALCLEANERS_API AParanormalCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AParanormalCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// Client'ta possession tamamlandığında çalışır. Can barı burada da kurulur çünkü
	// client'ta BeginPlay, possession replikasyonundan ÖNCE gelebilir — o durumda
	// BeginPlay'deki IsLocallyControlled() false döner ve bar hiç doğmazdı.
	// (Possess-BeginPlay sıralama tuzağı: aynı tuzağa AI controller'da da düşmüştük.)
	virtual void PawnClientRestart() override;

	// Pawn sahneden kalkarken (respawn'da eski ceset dahil) barı ekrandan söker
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Sunucuda possession tamamlanınca: PlayerState'teki kafa seçimini pawn'a uygular
	virtual void PossessedBy(AController* NewController) override;

	// Client'ta PlayerState replike olunca: kafa seçimi ancak burada bilinebilir.
	// (Bu sınıfta zaten bilinen sıralama tuzağı — BeginPlay PlayerState'ten önce gelebilir.)
	virtual void OnRep_PlayerState() override;

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- COMPONENTS ---

	// Gerçek FPS kamera: kapsüle göz hizasında sabitlenir, SpringArm YOK.
	// TryPickup/Throw/Melee trace'leri bu kameradan atıldığı için nişan hissi birebir doğrudur.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* CameraComp;

	// Yaratığın GÖRÜŞ algısına kayıt: motorun "tüm pawn'lar otomatik görüş kaynağıdır" varsayımına
	// güvenmek yerine açık kayıt — sürüm değişimlerinde (5.7→5.8) görüşün sessizce kopmasını önler.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI", meta = (AllowPrivateAccess = "true"))
	UAIPerceptionStimuliSourceComponent* StimuliSourceComp;

	// --- INPUT ---

	// Yürüme/zıplama vb. temel input'ları içeren varsayılan Mapping Context
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* DefaultMappingContext;

	// Fareye özel bakış hassasiyeti için opsiyonel ikinci context (atanmazsa kullanılmaz)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* MouseLookMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* LookAction;

	// Fareye özel bakış aksiyonu; atanmazsa LookAction kullanılır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MouseLookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* JumpAction;

	// Aşağıdaki aksiyonlar atanırsa C++ bağlar; atanmazsa sessizce es geçilir.
	// (BP'deki eski tuş node'ları ile ÇİFT bağlamayın — aynı input iki kez tetiklenir.)

	// E — bakılan eşyayı al (TryPickup)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* InteractAction;

	// Eldeki eşyayı fırlat (ThrowItem)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* ThrowAction;

	// Eldeki eşyayı kullan/aç-kapa (UseItem)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* UseAction;

	// Eldeki eşyayla vur (MeleeItem)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MeleeAction;

	// Eldeki eşyayı sessizce yere bırak (DropItem)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* DropAction;

	// Basılı tutarken koş (Started/Completed)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* SprintAction;

	// Basılı tutarken eğil (Started/Completed)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* CrouchAction;

	// --- PROPERTIES ---

	// Şu an elde tutulan eşya; tüm client'larda görünür olması için Replicated
	UPROPERTY(Replicated, BlueprintReadWrite, Category = "Gameplay")
	AInteractableItem* CurrentItem;

	// TryPickup trace menzili
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay")
	float InteractRange;

	// Pickup trace'inin YARIÇAPI. 0 = ince çizgi (eski davranış), >0 = kalın küre süpürmesi.
	// Küçük eşyalara (hançer vb.) tam nişan almak zor olduğu için forgiving bir yarıçap:
	// eşyanın tam üstüne değil YAKININA bakmak yeter. Sunucu menzil kontrolü değişmez.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gameplay")
	float PickupTraceRadius;

	// --- NOISE (gürültü motoru kancaları; bkz. UParanormalNoiseEmitter) ---

	// Koşarken periyodik ayak sesi şiddeti (yaratık duyar); 0 = koşma sessiz
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Noise")
	float SprintNoiseLoudness;

	// İki koşu ayak sesi raporu arasındaki süre (sn)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Noise")
	float SprintNoiseInterval;

	// Eşyayı yere bırakma sesi. Bilinçli olarak DÜŞÜK: Drop, fırlatmanın "sessiz" alternatifidir —
	// oyuncuya gürültüsüz oynama seçeneği bırakılır (sessizlik teması)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Noise")
	float DropNoiseLoudness;

	// --- MOVEMENT ---

	// Hızın TEK kaynağı bu iki değerdir: CharacterMovement'taki MaxWalkSpeed'i BP'den elle
	// değiştirmeyin — sprint bitince WalkSpeed geri yazılır, eliniz boşa gider.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float WalkSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float SprintSpeed;

	// Değiştiğinde tüm client'larda OnRep_IsSprinting hız senkronunu yapar (animasyon BP'si de okuyabilir)
	UPROPERTY(ReplicatedUsing = OnRep_IsSprinting, VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
	bool bIsSprinting;

	// --- HEALTH ---

	// Can/hasar/ölüm artık tek merkezde: UHealthComponent. Can değeri, MaxHealth ve replikasyon
	// bu component'te yaşar; BP'de canı ayarlamak için Components'ten HealthComp'u seçin.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	class UHealthComponent* HealthComp;

	// bIsDead sorgusunu component'e devreder (eski çağrı yerleri değişmeden çalışır)
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health")
	bool IsDead() const;

	// --- KİŞİSELLEŞTİRME (değişebilir kafa) ---

	// Gövde SABİT, kafa DEĞİŞKEN: kafa modelleri gövde mesh'ine değil, iskeletteki
	// kafa soketi kemiğine takılan ayrı component'lerdir. Kurulum + prosedürel
	// animasyon bu component'in işidir (bkz. UHeadAnimationComponent).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmetics", meta = (AllowPrivateAccess = "true"))
	UHeadAnimationComponent* HeadAnimComp;

	// Gövdenin prosedürel yürüyüşü (bkz. UCharacterAnimationComponent). Karakter rig'i
	// 8 kemik ve uzuvlar tek kemik olduğu için Mannequin animasyonu retarget edilmez,
	// yürüyüş koddan üretilir. Mesh'e ABP atanmışsa component ona dokunmaz.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cosmetics", meta = (AllowPrivateAccess = "true"))
	UCharacterAnimationComponent* BodyAnimComp;

	// Kafanın takılacağı kemik/soket adı. Blender rig'indeki kemik adı "KafaSoketi";
	// UE kemik adlarını soket gibi kabul ettiği için editörde ayrıca soket oluşturmak
	// ZORUNLU değildir (ince ayar isteyen iskelette soket açıp adını buraya yazar).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cosmetics")
	FName HeadAttachSocket;

	// Verilen id'nin kafasını kurar. PlayerState'ten (replikasyon) veya doğrudan
	// çağrılabilir; aynı kafa tekrar gelirse boşuna yeniden kurulmaz.
	UFUNCTION(BlueprintCallable, Category = "Cosmetics")
	void ApplySelectedHead(FName HeadId);

	// --- BİRİNCİ ŞAHIS GÖRÜNÜM ---

	// YALNIZCA SAHİBİNDE gizlenecek materyal slotları (ad ile — slot sırası değişirse
	// bozulmasın). Varsayılan: `M_SoketDelik`, yani boyun soketinin İÇ yüzeyi. Kameranın
	// tam altında kaldığı için birinci şahısta iç içe geçmiş bir karmaşa üretiyor;
	// zaten hiçbir bakış açısından görülmesi gereken bir yüzey değil.
	//
	// DIŞ gri metal halka (`M_SoketMetal`) BİLEREK dışarıda: o parçanın oyunda görünmesi
	// isteniyor. Listeye eklenirse boyunda gözle görülür bir boşluk kalır.
	//
	// Diğer oyuncularda ve gölgede GÖRÜNMEYE DEVAM EDER — onların bakışında zaten
	// kafa modeli soketin üstünü kapatır. Gizleme yerel bir görsel durumdur
	// (ShowMaterialSection replike edilmez), her makine kendi kararını verir.
	UPROPERTY(EditDefaultsOnly, Category = "First Person")
	TArray<FName> OwnerHiddenMaterialSlots;

	// YEREL oyuncunun kayıtlı seçimini sunucuya bildirir (GameInstance -> PlayerState).
	// Possession/replikasyon sırası ne olursa olsun güvenle birden çok kez çağrılabilir.
	void PushLocalHeadSelection();

	// --- STAMINA ---

	// Sprint enerjisi (bkz. UStaminaComponent): harcama/dolum/tükenme otoritesi bu
	// component'te, sunucuda yaşar. Enerji bitince sprint kesilir ve MinStaminaToSprint
	// dolana kadar yeniden başlatılamaz. Ayarlar: BP'de Components > StaminaComp > Details.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	UStaminaComponent* StaminaComp;

	// Can her değiştiğinde tetiklenir; UI/ses/ekran efekti tasarımcısı C++'a dokunmadan
	// Blueprint'te implement edebilir. HealthComp->OnHealthChanged'e bağlı kalır — bu sayede
	// mevcut can barı Blueprint'iniz HİÇ değişmeden çalışmaya devam eder.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health Events")
	void OnHealthChanged(float NewHealth, float MaxHealthValue);

	// Ölüm anında (tüm makinelerde) tetiklenir; ses/VFX/UI için Blueprint kancası
	UFUNCTION(BlueprintImplementableEvent, Category = "Health Events")
	void OnDeath();

	// --- UI ---

	// Ekrana basılacak can barı sınıfı. Varsayılan = UPlayerHealthBarWidget (koddan
	// kurulan minimalist bar; WBP GEREKMEZ). Tasarımcı görünümü değiştirmek isterse
	// bundan türeyen bir BP yapıp buraya atar — C++'a dokunmadan.
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UPlayerHealthBarWidget> HealthBarWidgetClass;

	// Yaşayan bar instance'ı; YALNIZCA bu pawn'ı yerel kontrol eden makinede var olur
	// (dedicated server ve diğer client'larda hiç yaratılmaz — UI kişiseldir)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI")
	UPlayerHealthBarWidget* HealthBarWidget;

	// --- FUNCTIONS ---

	// Alt sınıflar (özel karakter davranışları) ezebilsin diye virtual
	// Pickup an item
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	virtual void PickupItem(AInteractableItem* Item);

	// Throw the currently held item
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	virtual void ThrowItem();

	// Use the currently held item
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	virtual void UseItem();

	// Eldeki eşyayı fırlatmadan, sessizce yere bırak
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	virtual void DropItem();

	// Koşmayı aç/kapat; lokal hız anında değişir (gecikme hissi olmasın), sunucuya da bildirilir
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	void SetSprinting(bool bNewSprinting);

	// Elde tutulan eşyayı yakın dövüşte kullan (UMeleeComponent varsa)
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	virtual void MeleeItem();

	// Kameradan ileriye LineTrace atar; hedef uygunsa sunucuya pickup bildirir
	UFUNCTION(BlueprintCallable, Category = "Gameplay")
	void TryPickup();

protected:
	// --- SERVER RPCs ---
	// İstemci input'unu yetkili şekilde sunucuda işler (client-side prediction yok, otorite sunucuda)
	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerTryPickup(AInteractableItem* Item);

	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerThrowItem();

	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerUseItem();

	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerMeleeItem();

	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerDropItem();

	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerSetSprinting(bool bNewSprinting);

	// IInteractable uygulayan eşya-dışı hedeflerle (ritüel yuvası, ileride kapı/kol) etkileşim.
	// TryPickup'ın eşya bulamadığı ama interface bulduğu durumda çağrılır.
	UFUNCTION(Server, Reliable, WithValidation, Category = "Gameplay")
	void ServerInteract(AActor* Target);

	// --- INPUT HANDLERS ---
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	// ACharacter'ın kendi Crouch()/UnCrouch() fonksiyonlarıyla isim çakışmasın diye "Handle" öneki
	void HandleCrouchPressed();
	void HandleCrouchReleased();

	// --- SPRINT ---

	// bIsSprinting'e göre MaxWalkSpeed'i uygular; her makinede aynı hız için tek nokta
	void ApplySprintSpeed();

	// bIsSprinting replicate olduğunda client'ta hızı senkron tutar
	UFUNCTION()
	void OnRep_IsSprinting();

	// StaminaComp->OnStaminaDepleted'e bağlanır (yalnızca sunucu): enerji bitince
	// sprinti otoriter biçimde keser — client "koşuyorum" dese de hız düşer
	UFUNCTION()
	void HandleStaminaDepleted(UStaminaComponent* SC);

	// --- DEATH ---

	// HealthComp->OnHealthChanged'e bağlanır; BP'deki OnHealthChanged kancasını besler (UI)
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue);

	// HealthComp->OnDamaged'e bağlanır (yalnızca sunucu): vuran BAŞKA BİR OYUNCUYSA dost ateşi
	// olarak GameState olay kanalına bildirir; hasar defteri oradan faturalar
	UFUNCTION()
	void HandleDamagedForLedger(UHealthComponent* HC, float Damage, AController* InstigatedBy, AActor* DamageCauser);

	// Son koşu ayak sesi raporunun zamanı (yalnızca sunucuda anlamlı)
	float LastSprintNoiseTime;

	// HealthComp->OnDeath'e bağlanır. TÜM makinelerde görselleri uygular; SUNUCUDA ayrıca
	// ölüm politikasını çalıştırır (eşya bırak, GameMode'a/GameState'e haber, respawn zinciri).
	// Alt sınıflar özel ölüm davranışı için ezebilsin diye virtual.
	UFUNCTION()
	virtual void HandleDeath(UHealthComponent* HC, AController* Killer);

	// Ölümün GÖRSEL kısmı (ragdoll, collision kapatma); her makinede aynı ceset için ayrı tutulur
	void ApplyDeathVisuals();

	// --- UI (can barı) ---

	// Barı yaratıp viewport'a ekler ve HealthComp'a bağlar. Çift çağrıya karşı
	// korumalı (BeginPlay + PawnClientRestart ikisi de çağırabilir, bar TEK olur).
	// Yalnızca yerel PlayerController'ı olan makinede iş yapar.
	void CreateHealthBarWidget();

	// Barı viewport'tan söker (ölüm ve EndPlay'den çağrılır; yoksa sessizce geçer)
	void RemoveHealthBarWidget();

	// --- BİRİNCİ ŞAHIS GÖRÜNÜM ---

	// OwnerHiddenMaterialSlots'taki slotları kullanan mesh section'larını gizler.
	// Yalnızca pawn'ı YEREL olarak kontrol eden makinede iş yapar; bar üretimiyle
	// aynı yaşam döngüsü kancalarından çağrılır (BeginPlay + PawnClientRestart),
	// çünkü client'ta possession BeginPlay'den SONRA gelebilir.
	void ApplyFirstPersonBodyVisibility();
};
