// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UHealthComponent;

// UI için: can her değiştiğinde (hasar VE iyileşme) TÜM makinelerde tetiklenir.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealthChangedSignature, UHealthComponent*, HealthComp, float, NewHealth, float, MaxHealth);

// Oynanış tepkileri için: yalnızca hasar anında, yalnızca SUNUCUDA tetiklenir (kim vurdu bilgisiyle).
// Yaratık AI'ının "beni kim vurdu?" tepkisi buna bağlanır.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnDamagedSignature, UHealthComponent*, HealthComp, float, Damage, AController*, InstigatedBy, AActor*, DamageCauser);

// Ölüm/def olma anında TÜM makinelerde tetiklenir. Sahibi (Character/Creature/Prop) bu event'e
// bağlanıp "ölüm ne demek" politikasını kendi çalıştırır (ragdoll, ödül, respawn...). Component
// sadece "can bitti" tespitini yapar, sonucuna KARAR VERMEZ — o sorumluluk actor'da kalır.
// LastInstigator yalnızca sunucuda geçerlidir (client'larda null olabilir; ödül mantığı zaten
// sunucuda HasAuthority altında çalışır).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDeathSignature, UHealthComponent*, HealthComp, AController*, LastInstigator);

// Can, hasar alma, ölüm tespiti ve bunların replikasyonunu TEK yerde toplayan component.
// AParanormalCharacter, AParanormalCreature ve ADestructibleProp'un üçü de bunu kullanır;
// böylece can mantığı (clamp, replikasyon, "kim vurdu" zinciri) bir kez yazılır. Yeni hasar
// alan her şey (minibüs, ritüel objesi, gelecek yaratıklar) sadece bu component'i ekler.
UCLASS(ClassGroup = (Gameplay), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Sahibinin BP'sinde (component'i seçip Details'ten) ayarlanabilir başlangıç canı
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	float MaxHealth;

	// Değiştiğinde client'larda OnRep_Health -> OnHealthChanged tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_Health, VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	float Health;

	// Ölüm/def olma durumu; replicate olduğunda client'larda OnDeath tetiklenir (görseller için)
	UPROPERTY(ReplicatedUsing = OnRep_IsDead, VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	bool bIsDead;

	// --- DELEGATES (sahibi ve UI bunlara bağlanır) ---

	UPROPERTY(BlueprintAssignable, Category = "Health|Events")
	FOnHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health|Events")
	FOnDamagedSignature OnDamaged;

	UPROPERTY(BlueprintAssignable, Category = "Health|Events")
	FOnDeathSignature OnDeath;

	// --- API ---

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Health")
	float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	// İyileştirme (sadece sunucuda; ölüyken yok sayılır). İleride med-kit/ritüel için.
	UFUNCTION(BlueprintCallable, Category = "Health")
	void Heal(float Amount);

	// Canı doğrudan sıfırlar ve ölüm zincirini (OnDeath) tetikler — hasar sistemini ATLAYARAK.
	// "Hasar değil ama ölüm" senaryoları için: Empowered yaratığın scripted def edilmesi
	// (top vuruşu, büyüyle hapsetme; bkz. AParanormalCreature::ForceBanish). Sadece sunucuda;
	// zaten ölüyse yok sayılır. Ödül/bildirim zinciri normal ölümle aynı OnDeath'ten akar.
	UFUNCTION(BlueprintCallable, Category = "Health")
	void Kill(AController* Instigator);

protected:
	// Sahibinin OnTakeAnyDamage'ine bağlanır (yalnızca sunucuda); tüm hasar buradan akar
	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const class UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_IsDead();
};
