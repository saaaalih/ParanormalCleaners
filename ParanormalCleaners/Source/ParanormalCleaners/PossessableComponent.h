// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "PossessableComponent.generated.h"

class UPrimitiveComponent;
class AParanormalCreature;
class AController;

// Bir Actor'a "yaratık tarafından ele geçirilebilir" (possessed) davranışı kazandırır.
// Bu component'i BP'nin Components paneline eklemek = "bu eşya ele geçirilebilir" KUTUCUĞU.
// Parent sınıfa (AInteractableItem, ADestructibleProp veya düz AActor) hiç dokunulmaz;
// tıpkı ThrowableComponent/MeleeComponent gibi tip-bağımsız takılır. Böylece TV (prop),
// bıçak (item), sandalye — hepsi aynı yolla ele geçirilebilir olur.
//
// İKİ LANE AYRIMI (önemli):
//  - BU COMPONENT (mimari lane): ele geçirilmiş eşyanın DAVRANIŞI — havada süzülüp oyuncuya
//    fizikle savrulma (lunge), temas hasarı, gürültü, replikasyon, kırılınca yaratığı serbest
//    bırakma. Yani "kap" (vessel) tarafı.
//  - AI LANE (yaratık arkadaşının kodu): NE ZAMAN ve HANGİ eşyayı ele geçireceğine KARAR verir.
//    Sözleşme: FindNearestPossessable ile aday bul -> CanBePossessed ile ele -> ServerStartPossession.
//    Yaratık karar verir, component uygular — tıpkı AI/PerformAttack ayrımı gibi.
UCLASS(ClassGroup = (ItemBehaviors), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UPossessableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPossessableComponent();

protected:
	virtual void BeginPlay() override;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- AYARLAR (BP'den yaratık/eşya başına ayarlanır) ---

	// Instance bazında ele geçirmeyi geçici kapatmak için (component ekli kalır ama pasif).
	// Aday elemesi (CanBePossessed) bunu okur.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession")
	bool bCanBePossessed;

	// Ele geçirme kaç saniye sürer (0 = süresiz, yalnızca kap yok edilince veya elle biter).
	// Süre dolunca yaratık eşyanın konumunda tekrar belirir (kaçış DEĞİL — kap sağlam bıraktı).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession")
	float PossessionDuration;

	// Oyuncu aranırken taranacak yarıçap (cm). Bu menzilde yaşayan oyuncu yoksa lunge boşa gitmez, atlanır.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float TargetSearchRadius;

	// İki savrulma (lunge) arasındaki süre (sn)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float LungeInterval;

	// Her lunge'da hedefe doğru uygulanan impuls şiddeti (bVelChange=true; kütleden bağımsız)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float LungeImpulse;

	// Her lunge'a eklenen yukarı bileşen — eşya yerde sürünmesin, havada süzülüp dalsın
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float LungeUpImpulse;

	// Possession başlarken eşyanın yerden kalkması için tek seferlik yukarı impuls
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float InitialRiseImpulse;

	// Ele geçirilmiş eşya bir oyuncuya çarpınca verdiği hasar (instigator = yaratığın controller'ı,
	// yani "yaratık saldırısı" sayılır; dost ateşi DEĞİL)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float ContactDamage;

	// Aynı çarpma serisinde hasarın erimesin diye iki temas hasarı arasındaki asgari süre (sn)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Attack")
	float ContactDamageCooldown;

	// Her lunge'da yayılan gürültü (uçan/çığlık atan eşya gürültülüdür). Gürültü motoruna gider.
	// 0 = sessiz. Not: sesin sorumlusu yok (ownerless) — atmosferik/gelecekte çok-yaratık içindir.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession|Noise")
	float LungeNoiseLoudness;

	// --- DURUM (replike) ---

	// Şu an ele geçirilmiş mi; değişince client'larda OnRep_IsPossessed tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_IsPossessed, VisibleAnywhere, BlueprintReadOnly, Category = "Possession|State")
	bool bIsPossessed;

	// Bu eşyayı ele geçiren yaratık (hasar instigator zinciri + serbest bırakma için). Replike.
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Possession|State")
	AParanormalCreature* PossessingCreature;

	// --- AI LANE SÖZLEŞMESİ ---

	// Bu eşya ŞU AN ele geçirilebilir mi? (component aktif + zaten ele geçirilmemiş + geçerli owner +
	// oyuncunun elinde değil). Yaratık AI'ı aday elerken bunu çağırır.
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Possession")
	bool CanBePossessed() const;

	// Ele geçirmeyi başlatır (yalnızca sunucu). Başarılıysa true. Yaratık gövdesini gizler
	// (EnterPossession), eşya fiziğini canlandırır, lunge/süre timer'larını kurar.
	UFUNCTION(BlueprintCallable, Category = "Possession")
	bool ServerStartPossession(AParanormalCreature* Possessor);

	// Ele geçirmeyi normal yolla bitirir (yalnızca sunucu): yaratık eşyanın konumunda tekrar belirir.
	// (Kap yok edilince otomatik olan "kaçış" bitişinden FARKLI — bkz. OnOwnerDestroyed.)
	UFUNCTION(BlueprintCallable, Category = "Possession")
	void ServerEndPossession();

	// AI YARDIMCISI: Seeker'ın etrafında Radius içindeki ele geçirilebilir (CanBePossessed) en yakın
	// component'i döndürür; yoksa null. Yaratık AI'ı "çevrede ele geçirilecek ne var?" için çağırır.
	UFUNCTION(BlueprintCallable, Category = "Possession", meta = (DefaultToSelf = "Seeker"))
	static UPossessableComponent* FindNearestPossessable(AActor* Seeker, float Radius);

	// --- BLUEPRINT KANCALARI (VFX/ses; tasarımcı C++'a dokunmadan implement eder, tüm makinelerde) ---

	// Ele geçirme başladığında: TV'de parlayan gözler, eşyadan yaratık hırıltısı, aura
	UFUNCTION(BlueprintImplementableEvent, Category = "Possession|Events")
	void OnPossessionStarted();

	// Ele geçirme bittiğinde (normal bitiş veya kap yok olması): efektleri söndür
	UFUNCTION(BlueprintImplementableEvent, Category = "Possession|Events")
	void OnPossessionEnded();

	// Her savrulmada (lunge): çığlık/parçacık patlaması. TargetLocation = savrulunan yön noktası.
	UFUNCTION(BlueprintImplementableEvent, Category = "Possession|Events")
	void OnPossessedLunge(const FVector& TargetLocation);

protected:
	// Ele geçirme başladı/bitti kancasını tüm makinelerde tetikler (state-önemli, reliable)
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPossessionStateChanged(bool bStarted);

	// Lunge kancasını tüm makinelerde tetikler (sık + kozmetik, unreliable)
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastLungeFX(FVector TargetLocation);

	// bIsPossessed replike olduğunda client'ta (owner'ın kendi client'ında) durum senkronu — şu an
	// görsel iş multicast kancalarında yapıldığı için burada ek iş yok; ileride client tarafı gerekirse.
	UFUNCTION()
	void OnRep_IsPossessed();

	// Süre dolunca (sunucu): normal bitiş
	void HandleDurationExpired();

	// Lunge timer'ı (sunucu): en yakın oyuncuyu bul, ona doğru impuls uygula, FX + gürültü
	void HandleLungeTimer();

	// Ele geçirmeyi kapatır. bVesselDestroyed: kap yok edildiği için mi bitiyor (yaratık KAÇAR)
	// yoksa normal/süre bitişi mi (yaratık eşyanın konumunda BELİRİR).
	void EndPossession(bool bVesselDestroyed);

	// Owner fiziksel çarpması: ele geçirilmişken ve bir oyuncuya çarptıysa temas hasarı uygular (sunucu)
	UFUNCTION()
	void OnOwnerHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// Owner yok edilirse (prop canı bitip Destroy, ya da başka yolla): ele geçirilmişse yaratık kaçar
	UFUNCTION()
	void OnOwnerDestroyed(AActor* DestroyedActor);

	// Owner'ın kök primitive'i (fizik gövdesi)
	UPrimitiveComponent* GetOwnerPrimitive() const;

	// Menzildeki en yakın YAŞAYAN oyuncu pawn'ı (lunge hedefi); yoksa null
	AActor* FindNearestPlayer() const;

	FTimerHandle DurationTimerHandle;
	FTimerHandle LungeTimerHandle;
	float LastContactDamageTime;

	// Possession öncesi fizik simülasyon durumu — normal bitişte geri yükle (prop: kapalıydı)
	bool bPhysicsWasSimulating;
};
