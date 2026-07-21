// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MissionManagerComponent.generated.h"

// Tek bir görev hedefi ("Lanetli Eşyaları Yak: 0/3" gibi). Replike edilen dizinin elemanıdır;
// UI bu struct'ı doğrudan okuyup satır çizer.
USTRUCT(BlueprintType)
struct FMissionObjective
{
	GENERATED_BODY()

	// Sistemler arası eşleşme anahtarı (örn. "BurnCursedItems"); ARitualReceptacle bu ID ile ilerletir
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName ObjectiveID;

	// UI'da gösterilecek metin ("Lanetli Eşyaları Yak")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText DisplayText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	int32 CurrentCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	int32 TargetCount = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bCompleted = false;

	// RİTÜEL hedefi mi? Tamamlanınca: MissionPhase -> Extraction + sahnedeki tüm yaratıklar
	// Weakened olur (tasarım direği: ritüel = akıllı çözüm yolu)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bIsRitualObjective = false;

	// Bu hedefe ilerleme kaydedilebilmesi için ÖNCE tamamlanmış olması gereken hedefin ID'si.
	// None = önkoşul yok. Çok adımlı zincirin (mühimmat -> yakıt -> ateş) temeli: yakıt hedefi
	// önkoşulu "mühimmat" ise, mühimmat 3/3 olmadan yakıt yuvası eşya kabul etmez.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName PrerequisiteObjectiveID;
};

// Bir hedef değiştiğinde/eklediğinde/tamamlandığında tetiklenir (tüm makinelerde; UI buna bağlanır)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnObjectiveUpdatedSignature, const FMissionObjective&, Objective);

// GÖREV VE İLERLEYİŞ YÖNETİCİSİ: AParanormalGameState'in üzerinde default subobject olarak yaşar
// (GS->GetMissionManager()). Hedef listesini tutar, ilerletir, tamamlanınca sonuçlarını uygular.
// SUNUCU-YETKİLİ: Tüm yazma işlemleri yalnızca sunucuda çalışır; client'lar replike edilen
// Objectives dizisini okur, değişiklikleri OnRep -> OnObjectiveUpdated üzerinden duyar.
// Faz GEÇİŞ kararlarından yalnızca "ritüel bitti -> Extraction" burada; genel faz kuralları
// (Failed vb.) GameMode'da kalmaya devam eder.
UCLASS(ClassGroup = (Gameplay), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UMissionManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMissionManagerComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- PROPERTIES ---

	// Haritaya özgü öntanımlı hedefler (ileride GameState BP'si yapılırsa oradan doldurulur).
	// Sahneden gelen hedefler (ARitualReceptacle::EnsureObjective) bunların ÜZERİNE eklenir.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FMissionObjective> InitialObjectives;

	// Aktif hedef listesi; değişince client'larda OnRep_Objectives -> OnObjectiveUpdated
	UPROPERTY(ReplicatedUsing = OnRep_Objectives, VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FMissionObjective> Objectives;

	UPROPERTY(BlueprintAssignable, Category = "Mission|Events")
	FOnObjectiveUpdatedSignature OnObjectiveUpdated;

	// --- API (hepsi sunucu-yetkili; client çağrıları sessizce yok sayılır) ---

	// Hedef yoksa ekler, varsa DOKUNMAZ (idempotent). Sahnedeki her ARitualReceptacle
	// BeginPlay'de bunu çağırır: 1 kazan + 3 lanetli eşya koymak "Yak: 0/3" hedefini
	// kendiliğinden yaratır, tasarımcının ayrıca liste doldurması gerekmez.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void EnsureObjective(FName ObjectiveID, FText DisplayText, int32 TargetCount, bool bIsRitualObjective, FName PrerequisiteObjectiveID);

	// Hedefin sayacını ilerletir (ritüel yuvası, ileride: eşya kurtarma, bilgi toplama...).
	// Önkoşul tamamlanmamışsa ilerleme kaydedilmez (sıralı zincir güvenliği). Hedefe ulaşılınca
	// bCompleted olur ve tamamlanma sonuçları uygulanır (bkz. HandleObjectiveCompleted).
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void RegisterObjectiveProgress(FName ObjectiveID, int32 Amount = 1);

	// Bu hedef ŞU AN ilerleme kabul edebilir mi? (var + tamamlanmamış + önkoşulu tamamlanmış).
	// Ritüel yuvası eşyayı TÜKETMEDEN önce buna bakar: önkoşul bitmeden eşya boşa gitmesin.
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mission")
	bool CanRegisterProgress(FName ObjectiveID) const;

	// Verilen ID'li hedef tamamlandı mı? (yoksa false — henüz yaratılmamış önkoşula güvenli taraf)
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mission")
	bool IsObjectiveCompleted(FName ObjectiveID) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Mission")
	bool AreAllObjectivesCompleted() const;

protected:
	virtual void BeginPlay() override;

	// Tamamlanma SONUÇLARI (yalnızca sunucu): ritüel hedefiyse yaratıkları zayıflat + faza geç
	void HandleObjectiveCompleted(const FMissionObjective& Objective);

	// Hangi elemanın değiştiği bilinmediği için tüm liste yeniden yayınlanır (UI tam tazeleme yapar)
	UFUNCTION()
	void OnRep_Objectives();
};
