// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StaminaComponent.generated.h"

class UStaminaComponent;

// UI için: enerji her değiştiğinde (harcama VE dolum) TÜM makinelerde tetiklenir.
// (Sunucuda doğrudan, client'larda OnRep üzerinden — HealthComponent ile aynı desen.)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnStaminaChangedSignature, UStaminaComponent*, StaminaComp, float, NewStamina, float, MaxStamina);

// Enerji SIFIRLANDIĞI anda yalnızca SUNUCUDA tetiklenir. Sahibi (karakter) buna
// bağlanıp politikasını uygular (sprinti otoriter biçimde kes). Component sadece
// "enerji bitti" tespitini yapar, sonucuna karar vermez — sorumluluk actor'da (bkz. HealthComponent).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStaminaDepletedSignature, UStaminaComponent*, StaminaComp);

// Sprint enerjisi (stamina): harcama/dolum/tükenme ve replikasyonu TEK yerde toplayan
// component — UHealthComponent'in kardeşi. Sunucu-otoriter: harcama/dolum YALNIZCA
// sunucuda simüle edilir, client'lar replike değeri alır (UI zaten event-driven).
//
// Tükenme histerezisi: enerji 0'a inince bExhausted açılır ve MinStaminaToSprint'e
// dolana kadar sprint BAŞLATILAMAZ — yoksa 0 sınırında "koş-dur-koş" titremesi olur.
UCLASS(ClassGroup = (Gameplay), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStaminaComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Sahibinin BP'sinde (component'i seçip Details'ten) ayarlanabilir tavan
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina")
	float MaxStamina;

	// Değiştiğinde client'larda OnRep_Stamina -> OnStaminaChanged tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_Stamina, VisibleAnywhere, BlueprintReadOnly, Category = "Stamina")
	float Stamina;

	// Tükenme kilidi (histerezis): 0'da açılır, MinStaminaToSprint'te kapanır.
	// Replike — owning client'ın sprint ÖN kontrolü ve UI'ın "kilitli" rengi için.
	UPROPERTY(ReplicatedUsing = OnRep_Exhausted, VisibleAnywhere, BlueprintReadOnly, Category = "Stamina")
	bool bExhausted;

	// Koşarken saniyede harcanan enerji (varsayılan: ~5.5 sn kesintisiz sprint)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina")
	float SprintDrainPerSecond;

	// Harcama durduktan sonra saniyede dolan enerji
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina")
	float RegenPerSecond;

	// Son harcamadan sonra dolumun başlaması için beklenen süre (sn) —
	// "shift'i pompalayarak" bedava enerji kaçağını engeller
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina")
	float RegenDelay;

	// Tükenme sonrası sprintin yeniden açılması için gereken enerji tabanı
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina")
	float MinStaminaToSprint;

	// --- DELEGATES ---

	UPROPERTY(BlueprintAssignable, Category = "Stamina|Events")
	FOnStaminaChangedSignature OnStaminaChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stamina|Events")
	FOnStaminaDepletedSignature OnStaminaDepleted;

	// --- API ---

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Stamina")
	float GetStamina() const { return Stamina; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Stamina")
	float GetStaminaPercent() const { return MaxStamina > 0.f ? Stamina / MaxStamina : 0.f; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Stamina")
	bool IsExhausted() const { return bExhausted; }

	// Sprint BAŞLATILABİLİR/SÜRDÜRÜLEBİLİR mi? Hem client ön kontrolünde (his) hem
	// sunucu doğrulamasında (otorite) kullanılır — iki taraf da aynı kuralı okur.
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Stamina")
	bool CanSprint() const { return !bExhausted && Stamina > 0.f; }

	// Karakter (yalnızca sunucuda) "şu an gerçekten koşuyor" bilgisini besler;
	// harcama/dolum kararını component kendi Tick'inde bu bayrağa göre verir
	void SetDraining(bool bNewDraining);

protected:
	UFUNCTION()
	void OnRep_Stamina();

	UFUNCTION()
	void OnRep_Exhausted();

	// Sunucuda: karakter sprint halinde ve gerçekten hareket ediyor mu?
	bool bDraining;

	// Son harcama anı (sunucu saati) — RegenDelay bunun üzerinden ölçülür
	float LastDrainTime;
};
