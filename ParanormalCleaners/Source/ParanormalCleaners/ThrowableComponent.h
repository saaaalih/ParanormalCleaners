// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "ThrowableComponent.generated.h"

class UPrimitiveComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class AController;

// Bir Item'a "fırlatılabilir" davranışı kazandırır.
// AInteractableItem hiyerarşisine DOKUNMADAN, bu component'i constructor'ında ekleyen
// herhangi bir Item fırlatma yeteneği kazanır. Fırlatma fiziği/hasarı tek bu sınıfta yaşar;
// algoritma değişirse (örn. yörünge hesaplama, hasar formülü) tek nokta güncellenir, Item
// class'larının içine tekrar dokunulmaz. Bkz. MeleeComponent — aynı Item'a ikisi birden eklenebilir.
UCLASS(ClassGroup = (ItemBehaviors), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UThrowableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UThrowableComponent();

protected:
	virtual void BeginPlay() override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable")
	float ThrowSpeed;

	// Açıkken fırlatma anında eşya, BladeAxis'ini (uzunluk ekseni) fırlatma yönüne çevirir:
	// UÇ, atılan yere doğru bakar. Fizik gövdesini ETeleportType::TeleportPhysics ile döndürerek
	// yapılır — dönüşten sahte hız türetmez (eski "itki patlaması" bug'ının kök çözümü). bSpinWhileThrown
	// açıksa hizalama sadece BAŞLANGIÇ açısını verir, sonra tumbling devralır.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable")
	bool bAlignToThrowDirection;

	// Çarpma anında verilecek sabit hasar; vertical slice için hıza göre ölçeklendirme yok (ileride eklenebilir)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable")
	float ThrowDamage;

	// --- Temas Hasarı (Contact Damage) ---
	// Sorun: OnComponentHit HER fiziksel temasta tetiklenir — yerde duran bir eşyanın ÜSTÜNDEN
	// geçmek/ona sürtmek bile "çarpma" sayılır. Bıçak dışındaki eşyalarda (şişe, tava) yerde
	// dururken sana dokunması hasar vermemeli; yalnızca FIRLATILDIĞINDA hasar vermeli.
	//
	// Ayrım hıza göre yapılır: çarpma anında eşyanın hızı ThrownImpactSpeed'i aşıyorsa "fırlatma
	// çarpması" (tam ThrowDamage / bölgesel kurallar), aşmıyorsa "temas/dokunma" (idle) sayılır.
	// Idle temaste:
	//   - bDealContactDamage KAPALI (varsayılan): hiç hasar yok (şişe/tava — sadece atınca vurur)
	//   - bDealContactDamage AÇIK (bıçak): ContactDamage kadar AZALTILMIŞ hasar. Elden atmadan
	//     sadece bıçağın tehlikeli (blade) yerine değmek de acıtır ama fırlatma kadar değil.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Contact Damage")
	bool bDealContactDamage;

	// Idle temaste (fırlatma değil, sadece dokunma) verilecek azaltılmış hasar. bUseDirectionalDamage
	// açıksa yalnızca blade (tehlikeli) bölgeye değince uygulanır — kabzaya dokunmak acıtmaz.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Contact Damage", meta = (EditCondition = "bDealContactDamage"))
	float ContactDamage;

	// Çarpma anındaki eşya hızı (cm/s) bunu aşarsa "fırlatma çarpması" (tam hasar), altındaysa
	// "temas/dokunma" sayılır. Fırlatma hızı (ThrowSpeed) bunun çok üstündedir; yürürken eşyaya
	// dokunmak/üstünden geçmek (eşya ~duruyorken) bunun altında kalır. Ayrımı buradan ayarla.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Contact Damage")
	float ThrownImpactSpeed;

	// --- Kontrollü Dönüş (Spin) ---
	// Açıldığında, fırlatma anında TEK SEFERLİK açısal hız verilir (SetPhysicsAngularVelocityInDegrees);
	// rotasyonun geri kalanını fizik çözücü translation'la birlikte kendi normal entegrasyon
	// döngüsünde hesaplar. (Önceki tasarım her frame elle transform yazıyordu — bu, Chaos'ta
	// translation'ı tamamen donduruyordu; log ile doğrulanıp kaldırıldı.)
	// Dönüş EKSENİ artık sabit/authored değil: BladeAxis (uzunluk ekseni) ile fırlatma yönünün
	// cross product'ından hesaplanır (bkz. Throw()) — bıçağın kendi uzun ekseni etrafında (kurşun
	// gibi) değil, gerçekçi bir "tumbling" (uca/kabzaya dik eksende) dönmesi için. Burada sadece HIZ ayarlanır.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Spin")
	bool bSpinWhileThrown;

	// Saniyede derece cinsinden dönüş hızı
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Spin", meta = (EditCondition = "bSpinWhileThrown"))
	float SpinSpeedDegrees;

	// --- Bölgesel Hasar (Kabza / Ağız-Uç) ---
	// Kapalıyken davranış eskisiyle birebir aynıdır (nereye çarparsa çarpsın hasar verir).

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Hit Zone")
	bool bUseDirectionalDamage;

	// Owner'ın lokal uzayında, pivot noktasından itibaren "kabza" (hasar vermeyen) bölgesinin
	// uzunluğu (cm). Bu mesafenin İÇİNDEKİ çarpmalar hasar vermez, DIŞINDAKİLER tam hasar verir.
	// Değeri sahnede Play yapıp bDebugDrawHits açarak (kırmızı/yeşil noktalarla) ayarlamak en kolayı.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Hit Zone", meta = (EditCondition = "bUseDirectionalDamage"))
	float HandleZoneLength;

	// Kabza->uç yönünün owner'ın hangi lokal ekseni boyunca uzandığı (mesh'in pivot/import yönüne göre)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Hit Zone", meta = (EditCondition = "bUseDirectionalDamage"))
	TEnumAsByte<EAxis::Type> BladeAxis;

	// Kabzaya isabet ettiğinde tamamen sessiz kalmak yerine küçük bir "tosla" hasarı vermek istersen (opsiyonel)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Hit Zone", meta = (EditCondition = "bUseDirectionalDamage"))
	float HandleHitDamage;

	// HandleZoneLength'i ayarlarken çarpma noktasını sahnede görselleştirir (yeşil = hasar verir, kırmızı = kabza)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Hit Zone", meta = (EditCondition = "bUseDirectionalDamage"))
	bool bDebugDrawHits;

	// --- Saplanma (Stick On Hit) ---
	// Açıldığında, çarpma anında fizik durur ve eşya çarptığı component'e attach edilir (saplanmış
	// gibi kalır; hareketli bir hedefe çarparsa onunla birlikte hareket eder). bSpinWhileThrown
	// kapalıyken (mermi gibi düz uçuş) kullanmak için tasarlandı.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Stick")
	bool bStickOnHit;

	// --- Kırılma (Break On Impact) ---
	// Açıldığında, eşya yeterince hızlı (BreakImpactSpeed üstünde) bir çarpma yaşarsa PARÇALANIR:
	// mesh gizlenir, collision kapanır ve OnBreak BP kancası (kıymık/cam sesi/Niagara) TÜM
	// makinelerde tetiklenir; ardından actor sunucuda yok edilir. Şişe/vazo gibi "atınca kırılan"
	// eşyalar için. Kırılma hasardan BAĞIMSIZDIR — çarpma hasarı yine normal kurallarla uygulanır.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Break")
	bool bBreakOnImpact;

	// Çarpma anındaki eşya hızı (cm/s) bunu aşarsa eşya kırılır. Yavaş düşürme/dokunma kırmaz.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Break", meta = (EditCondition = "bBreakOnImpact"))
	float BreakImpactSpeed;

	// Kırılma anı: kıymık/cam sesi/Niagara için tasarımcı kancası. Multicast ile tüm makinelerde çalışır.
	UFUNCTION(BlueprintImplementableEvent, Category = "Throwable|Break")
	void OnBreak(const FVector& Location);

	// --- İz Efekti (Trail) ---
	// Açıldığında fırlatma anında TrailEffect'ten bir Niagara instance'ı spawn edilip bıçağa
	// attach edilir; bStickOnHit tetiklendiğinde (saplandığında) Deactivate() ile durdurulur —
	// yeni parçacık üretimi biter, var olanlar sistemin kendi ayarına göre söner.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Trail")
	bool bSpawnTrailOnThrow;

	// Details panelinden atanacak Niagara System asset'i (ribbon/trail); C++ sadece spawn/durdurma mantığını kurar
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Trail", meta = (EditCondition = "bSpawnTrailOnThrow"))
	UNiagaraSystem* TrailEffect;

	// Runtime'da spawn edilen instance; Details panelinde görünmez
	UPROPERTY(Transient)
	UNiagaraComponent* ActiveTrailComponent;

	// --- Çarpma Gürültüsü (Noise) ---
	// Fırlatılan/devrilen eşyanın her fiziksel çarpması gürültü motoruna rapor edilir; yaratık
	// duyar ve sesin konumuna gelir. 0 = bu eşya sessiz çarpar (örn. yastık).

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Noise")
	float ImpactNoiseLoudness;

	// Yerde sekip yuvarlanan eşya her temasta ayrı gürültü olayı ÜRETMESİN diye iki rapor
	// arasındaki asgari süre (sn)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Noise")
	float ImpactNoiseCooldown;

	// Owner'ı elden ayırıp (Drop) fiziksel impuls uygular. Ayırma sorumluluğu hâlâ
	// Item'ın kendisinde (AInteractableItem::Drop); component onu SADECE çağırır, tekrar yazmaz.
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	void Throw(FVector Direction);

	// Eşya tekrar alındığında (AInteractableItem::Interact() tarafından çağrılır) önceki
	// fırlatmadan kalmış olabilecek trail'i anında yok eder — Deactivate() değil DestroyComponent(),
	// çünkü elde tekrar tutulan bir eşyanın arkasında sönmeyi bekleyen bir iz istemiyoruz.
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	void StopTrail();

	// Askıya alma: açıkken OnOwnerHit hiç iş yapmaz (hasar/kırılma/gürültü/saplanma yok).
	// UPossessableComponent, eşya ele geçirilmişken bunu açar — uçan bir bıçak hem possession hem
	// throwable hasarı vermesin veya sert çarpınca erken kırılıp possession'ı bozmasın diye. Runtime
	// durumu (transient); BP'de görünmez, possession bitince geri kapatılır.
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	void SetSuspended(bool bNewSuspended) { bSuspended = bNewSuspended; }

protected:
	// Fırlatma anında eşyayı tutan pawn'ın controller'ı; çarpma hasarında EventInstigator olarak
	// geçilir ki hasarı/öldürmeyi KİMİN yaptığı bilinsin (coin/puan ödülü buna dayanır).
	// WeakPtr: fırlatan oyuncu eşya havadayken oyundan çıkarsa dangling pointer kalmaz.
	TWeakObjectPtr<AController> ThrowerController;

	// Owner'ın Root'undaki fizik bileşenine çarpma anında sunucu otoritesinde hasar uygular
	UFUNCTION()
	void OnOwnerHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// Çarpma noktası owner'ın lokal uzayında BladeAxis boyunca HandleZoneLength'i aşıyor mu (yani ağız/uç mü)?
	bool IsBladeHit(const FHitResult& Hit) const;

	// Kırılmayı tüm makinelerde oynatır (OnBreak + mesh gizle/collision kapat). Sunucudan çağrılır.
	UFUNCTION(NetMulticast, Reliable)
	void MulticastBreak(FVector Location);

	// Eşyayı kır: multicast + sunucuda gecikmeli yok etme. Çift tetiklenmeyi bHasBroken engeller.
	void BreakItem(const FVector& Location);

	// Zaten kırıldıysa tekrar kırma (birden çok çarpma event'i gelebilir)
	bool bHasBroken;

	// BladeAxis (X/Y/Z) seçimini owner'ın lokal uzayında karşılık gelen birim vektöre çevirir
	FVector GetLocalBladeAxisVector() const;

	UPrimitiveComponent* GetOwnerPrimitive() const;

	// Son gürültü raporunun zamanı; ImpactNoiseCooldown ile karşılaştırılır
	float LastImpactNoiseTime;

	// Possession sırasında OnOwnerHit'i tamamen susturmak için (bkz. SetSuspended). Replike edilmez;
	// hasar/kırılma sunucuda değerlendirildiği için sunucudaki değer belirleyicidir.
	bool bSuspended;
};
