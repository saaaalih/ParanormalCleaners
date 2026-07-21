// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ParanormalNoiseEmitter.generated.h"

// KÜRESEL GÜRÜLTÜ MOTORU: Oyundaki her "ses çıkaran" eylem (koşma, eşya düşürme, fırlatma
// çatırtısı, prop yıkılması, ritüel patlaması...) tek bu kapıdan geçer. İçeride UE'nin yerleşik
// AI Perception işitme altyapısına (UAISense_Hearing::ReportNoiseEvent) rapor verir; yaratığın
// kulağı (ACreatureAIController'daki Hearing config) bu raporları duyar.
//
// Neden statik bir kütüphane (Subsystem değil): Şu an gürültünün tutulan bir durumu yok —
// her çağrı anlık bir olaydır. İleride "bölge bazlı gürültü haritası" veya fear sistemi
// gürültü GEÇMİŞİ isterse bu API bozulmadan arkasına bir Subsystem konabilir.
//
// SUNUCU-YETKİLİ: Client'ta çağrılırsa sessizce yok sayılır — AI algısı yalnızca sunucuda
// beslenmelidir (yaratık AI'ı zaten sadece sunucuda koşuyor).
UCLASS()
class PARANORMALCLEANERS_API UParanormalNoiseEmitter : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Dünyaya bir gürültü olayı yayınlar (yalnızca sunucuda işler).
	// - Source: Sesi çıkaran actor (eşya, prop, yuva...). Log/ileri kullanım için; algıya gitmez.
	// - Location: Sesin dünya konumu — yaratık BURAYA bakmaya gelir (kaynağın güncel konumuna değil).
	// - Loudness: Dinleyicinin HearingRange'ini ÇARPAN katsayı (UE Hearing kuralı):
	//   1.0 = normal duyulur, 0.5 = yarı mesafeden, 5.0 = "tüm ev duydu". 0 veya altı = yok sayılır.
	// - NoiseInstigator: Sesin SORUMLUSU (genelde oyuncu pawn'ı). AI Perception'da stimulus
	//   actor'ı olur; null ise ses "sahipsiz"dir ama yine de duyulur (konuma bakılır).
	// - MaxRange: 0 = sınırsız (Loudness * HearingRange belirler); >0 ise ses bu mesafeyi asla aşamaz.
	UFUNCTION(BlueprintCallable, Category = "Noise", meta = (WorldContext = "WorldContextObject"))
	static void EmitNoise(const UObject* WorldContextObject, AActor* Source, FVector Location, float Loudness, AActor* NoiseInstigator, float MaxRange = 0.f);
};
