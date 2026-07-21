// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "MeleeComponent.generated.h"

// Bir Item'a "elde vurulabilir" (yakın dövüş) davranışı kazandırır.
// ThrowableComponent'ten tamamen bağımsızdır; bu yüzden bir Item ikisini birden
// ekleyerek çoklu kalıtıma (multiple inheritance) hiç gerek kalmadan hem fırlatılabilir
// hem vurulabilir olabilir. Vuruş mantığı (trace/hasar/cooldown) tek bu sınıfta yaşar.
UCLASS(ClassGroup = (ItemBehaviors), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UMeleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMeleeComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee")
	float MeleeDamage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee")
	float SwingRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee")
	float SwingCooldown;

	// Wielder'ın baktığı yönde küre iz sürer (sphere trace) ve vurduğu ilk actor'e
	// sunucu otoritesinde hasar uygular. Cooldown içindeyse veya yetkisizse false döner.
	UFUNCTION(BlueprintCallable, Category = "Melee")
	bool Swing(AActor* Wielder, FVector TraceStart, FVector TraceDirection);

	UFUNCTION(BlueprintCallable, Category = "Melee")
	bool CanSwing() const;

	// Vuruş isabet ettiğinde VFX/ses/animasyon için tasarımcının Blueprint'te
	// C++'a dokunmadan yakalayabileceği kanca
	UFUNCTION(BlueprintImplementableEvent, Category = "Melee Events")
	void OnSwingHit(AActor* HitActor, const FHitResult& Hit);

protected:
	float LastSwingTime;
};
