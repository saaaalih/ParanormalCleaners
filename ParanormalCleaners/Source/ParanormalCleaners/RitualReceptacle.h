// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IInteractable.h"
#include "RitualReceptacle.generated.h"

class UStaticMeshComponent;
class AParanormalCharacter;

// RİTÜEL YUVASI (Kazan / Fırın / Altar...): Oyuncunun taşıdığı ritüel objesini kabul eden,
// yok eden ve sinyal yayan etkileşim noktası. "Kütüphane" haritasının Yakma Ritüeli bunun
// üzerine kurulur; sonraki haritalar alt sınıf/BP ile çeşitlenir.
//
// Akış (tamamı sunucuda): Oyuncu elinde eşyayla E'ye basar -> karakterin ServerInteract RPC'si
// IInteractable üzerinden OnInteract'ı çağırır -> tag doğruysa eşya elden alınıp yok edilir ->
// DEVASA gürültü yayılır (yaratık gelir: ritüel risklidir, tasarım gereği) -> görev yöneticisinde
// sayaç ilerler (3/3'te yaratık zayıflar + Extraction). VFX/ses BP kancalarından oynatılır.
UCLASS()
class PARANORMALCLEANERS_API ARitualReceptacle : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARitualReceptacle();

protected:
	virtual void BeginPlay() override;

public:
	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* StaticMeshComp;

	// --- RITUAL ---

	// Kabul edilen eşyanın Actor Tag'i: BP'de ritüel objesinin Details > Actor > Tags listesine
	// bu isim eklenir. Kalıtım kontrolü DEĞİL tag kontrolü seçildi — component tabanlı eşya
	// mimarisiyle tutarlı: HERHANGİ bir AInteractableItem tag eklenerek ritüel objesi olur.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	FName RequiredItemTag;

	// Bu yuvanın beslediği görev hedefi; BeginPlay'de yoksa otomatik oluşturulur (EnsureObjective)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	FName ObjectiveID;

	// Görev UI'ında görünecek metin ("Lanetli Eşyaları Yak")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	FText ObjectiveDisplayText;

	// Ritüelin tamamlanması için gereken toplam eşya sayısı (0/3'teki 3)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	int32 ObjectiveTargetCount;

	// Bu yuvanın hedefinin önkoşulu (bkz. FMissionObjective::PrerequisiteObjectiveID). Örn. gemi
	// topunda "yakıt" yuvası önkoşulu "mühimmat" ise, mühimmat hedefi bitmeden yakıt kabul etmez —
	// yuva eşyayı TÜKETMEDEN reddeder. None = önkoşul yok.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	FName PrerequisiteObjectiveID;

	// true ise hedef tamamlanınca yaratık Weakened + faz Extraction olur (bkz. MissionManager).
	// Yan görev yuvaları (örn. "çöpleri yak") için kapatılabilir.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	bool bIsRitualObjective;

	// Bakınca görünecek etkileşim yazısı
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual")
	FText InteractionPromptText;

	// --- NOISE ---

	// Eşya kabul edilince yayılan gürültünün şiddeti. Bilinçli olarak ÇOK yüksek varsayılan:
	// ritüel adımı atmak yaratığı ayağına çağırır — "sessiz ol ya da hızlı ol" gerilimi buradan doğar.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ritual|Noise")
	float AcceptNoiseLoudness;

	// --- IInteractable ---

	virtual void OnInteract_Implementation(AActor* InteractingActor) override;
	virtual bool CanInteract_Implementation() const override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	// --- BLUEPRINT HOOKS (VFX/ses; tasarımcı C++'a dokunmadan implement eder, TÜM makinelerde tetiklenir) ---

	// Geçerli bir ritüel objesi kabul edildi (alev parlaması, gong sesi...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Ritual|Events")
	void OnRitualItemAccepted(AParanormalCharacter* ByPlayer);

	// Eşyasız veya yanlış eşyayla etkileşim denendi ("olmaz" sesi, kısa titreme...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Ritual|Events")
	void OnRitualItemRejected(AParanormalCharacter* ByPlayer);

protected:
	// BP kancalarını tüm client'larda tetikler (efekt herkes tarafından görülsün)
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastItemAccepted(AParanormalCharacter* ByPlayer);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastItemRejected(AParanormalCharacter* ByPlayer);
};
