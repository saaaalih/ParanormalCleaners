// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IInteractable.h"
#include "InteractableItem.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class AParanormalCharacter;

UCLASS()
class PARANORMALCLEANERS_API AInteractableItem : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AInteractableItem();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* StaticMeshComp;

	// İleride yakınlık bazlı UI/prompt (örn. "E - Al") için kullanılabilir
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USphereComponent* CollisionSphereComp;

	// --- PROPERTIES ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Properties")
	float ItemWeight;

	// Elde tutulma durumu; değiştiğinde tüm client'larda OnRep_IsPickedUp tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_IsPickedUp, EditAnywhere, BlueprintReadWrite, Category = "Item Properties")
	bool bIsPickedUp;

	// --- FUNCTIONS ---

	// Alt sınıflar (el feneri, süpürge, dedektör vb.) davranışı ezebilsin diye virtual
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Interact(AParanormalCharacter* Interactor);

	// Eşyayı bırak/ayır
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Drop();

	// Elde tutulurken aktif kullanım/tüketim davranışı için genişletilebilir kanca.
	// Karakter tarafında tip bazlı Cast eklemeye gerek kalmadan, ileride eklenecek
	// her yeni eşya tipi (UsableItem, Consumable vb.) bu fonksiyonu ezerek kendi davranışını tanımlayabilir.
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Use();

	// --- IInteractable ---
	// Mevcut Interact() akışını değiştirmez; sadece onu ortak sözleşme üzerinden de
	// çağrılabilir hale getirir. Yetki kontrolü hâlâ Interact() içinde (HasAuthority()).
	virtual void OnInteract_Implementation(AActor* InteractingActor) override;
	virtual bool CanInteract_Implementation() const override;
	virtual FText GetInteractionPrompt_Implementation() const override;

protected:
	// bIsPickedUp replicate olduğunda fizik/collision durumunu client'ta senkron tutar
	UFUNCTION()
	virtual void OnRep_IsPickedUp();
};
