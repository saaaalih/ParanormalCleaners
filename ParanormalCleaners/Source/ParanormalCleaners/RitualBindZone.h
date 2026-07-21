// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IInteractable.h"
#include "RitualBindZone.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AParanormalCharacter;
class AParanormalCreature;

// RİTÜEL ZİNCİRLEME NOKTASI: İşaretli bir bölge. Yaratık bu bölgenin İÇİNDEYKEN oyuncu ritüel
// eşyasıyla etkileşince (E) yaratık oraya SABİTLENİR — süresiz stun + hareket kilidi, serbest
// bırakılana ya da def edilene kadar. Gemi haritasında "topun tam baktığı noktada yaratığı zincirle,
// sonra topu ateşle" akışının ayağıdır (ForceBanish ile birleşir).
//
// RitualReceptacle'ın kardeşi: aynı IInteractable + ServerInteract akışı, aynı tag deseni. Farkı,
// eşyayı hedefe çevirmek yerine BÖLGEDEKİ YARATIĞA süresiz stun uygulamasıdır (ApplyStun(0)).
UCLASS()
class PARANORMALCLEANERS_API ARitualBindZone : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARitualBindZone();

protected:
	virtual void BeginPlay() override;

public:
	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* SceneRoot;

	// Zincir/mühür görseli (opsiyonel, kozmetik)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* StaticMeshComp;

	// Yaratığın "içeride" sayıldığı hacim; zincirleme yalnızca içeride yaratık varken çalışır
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* BindVolume;

	// --- BIND ---

	// Zincirlemeyi tetiklemek için gereken eşyanın Actor Tag'i (RitualReceptacle ile aynı desen:
	// kalıtım değil TAG kontrolü). BP'de eşyanın Details > Actor > Tags listesine eklenir.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bind")
	FName RequiredItemTag;

	// true ise zincirleme başarılı olunca eşya tüketilir (RitualReceptacle gibi); false = eşya elde kalır
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bind")
	bool bConsumeItem;

	// Bakınca görünecek etkileşim yazısı
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bind")
	FText InteractionPromptText;

	// --- NOISE ---

	// Zincirleme anında yayılan gürültü şiddeti (ritüel = risk; yaratık zaten burada ama tasarım gereği ses çıkar)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bind|Noise")
	float BindNoiseLoudness;

	// Şu an zincirlenmiş yaratık (yalnızca sunucuda anlamlı); serbest bırakma/def için tutulur
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bind")
	AParanormalCreature* BoundCreature;

	// --- API ---

	// Zincirlenmiş yaratığı serbest bırakır: süresiz stun'ı biter, AI kaldığı yerden devam eder.
	// Sadece sunucu (tuzak çözme, ritüel iptali). Def edilen yaratık için no-op'tur.
	UFUNCTION(BlueprintCallable, Category = "Bind")
	void ReleaseCreature();

	// --- IInteractable ---

	virtual void OnInteract_Implementation(AActor* InteractingActor) override;
	virtual bool CanInteract_Implementation() const override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	// --- BLUEPRINT HOOKS (VFX/ses; TÜM makinelerde tetiklenir) ---

	// Yaratık başarıyla zincirlendi (zincir sesi, mühür parlaması, yaratık çığlığı)
	UFUNCTION(BlueprintImplementableEvent, Category = "Bind|Events")
	void OnCreatureBound(AParanormalCreature* Creature, AParanormalCharacter* ByPlayer);

	// Zincirleme reddedildi: eşyasız/yanlış eşya veya bölgede zincirlenebilir yaratık yok
	UFUNCTION(BlueprintImplementableEvent, Category = "Bind|Events")
	void OnBindRejected(AParanormalCharacter* ByPlayer);

	// Zincirlenmiş yaratık serbest bırakıldı
	UFUNCTION(BlueprintImplementableEvent, Category = "Bind|Events")
	void OnCreatureReleased(AParanormalCreature* Creature);

protected:
	// BindVolume içindeki (henüz def edilmemiş) ilk yaratığı döner; yoksa null
	AParanormalCreature* FindCreatureInside() const;

	// BP kancalarını tüm client'larda tetikler
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBound(AParanormalCreature* Creature, AParanormalCharacter* ByPlayer);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastRejected(AParanormalCharacter* ByPlayer);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastReleased(AParanormalCreature* Creature);
};
