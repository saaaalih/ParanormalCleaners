// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IInteractable.h"
#include "DestructibleProp.generated.h"

class UStaticMeshComponent;
class UHealthComponent;

UCLASS()
class PARANORMALCLEANERS_API ADestructibleProp : public AActor, public IInteractable
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ADestructibleProp();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* StaticMeshComp;

	// Can/hasar ortak component'te (oyuncu/yaratıkla aynı sistem). MaxHealth: Components > HealthComp.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UHealthComponent* HealthComp;

	// --- BILLING (bölüm sonu faturası) ---

	// Fatura ekranında görünecek isim ("Antika Vazo"); boş bırakılırsa actor adı kullanılır
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop|Billing")
	FString PropDisplayName;

	// Bu prop kırıldığında ödül havuzundan düşülecek coin cezası ("minimum hasar = max ödül"
	// tasarım direğinin somutlaştığı yer — değerli eşyaya yüksek ceza yazılır)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop|Billing")
	int32 PenaltyCost;

	// --- NOISE ---

	// Kırılma anında yayılan gürültünün şiddeti (yaratık duyar ve gelir; "panikleyip kırma"
	// davranışının çifte cezası: coin gider + yaratık ayağa gelir)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop|Noise")
	float DestructionNoiseLoudness;

	// --- FUNCTIONS ---

	// Can 0'a düşünce çağrılır (sunucuda actor'ı yok eder). Alt sınıflar ezebilsin diye virtual.
	UFUNCTION(BlueprintCallable, Category = "Prop Functions")
	virtual void OnDestroyedProp();

	// Health her değiştiğinde tetiklenir; VFX/ses/animasyon tasarımcısı C++'a dokunmadan
	// bu event'i Blueprint'te implement edebilir. HealthComp->OnHealthChanged'e bağlı kalır.
	UFUNCTION(BlueprintImplementableEvent, Category = "Prop Events")
	void OnHealthChanged(float NewHealth, float MaxHealthValue);

	// --- IInteractable ---
	// Şu an "E ile etkileşim" davranışı yok, sadece hasar sistemine tepki veriyor.
	// Kapı/kol gibi ileride E ile açılabilecek Environment objeleri kendi alt sınıflarında override edebilir.
	virtual bool CanInteract_Implementation() const override;

protected:
	// HealthComp->OnHealthChanged'e bağlanır; BP kancasını (OnHealthChanged) besler
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* HC, float NewHealth, float MaxHealthValue);

	// HealthComp->OnDeath'e bağlanır; yıkım mantığını çalıştırır
	UFUNCTION()
	void HandleDestroyed(UHealthComponent* HC, AController* LastInstigator);
};
