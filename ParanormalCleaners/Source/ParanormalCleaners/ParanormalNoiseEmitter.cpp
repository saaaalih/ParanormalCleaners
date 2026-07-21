// Fill out your copyright notice in the Description page of Project Settings.


#include "ParanormalNoiseEmitter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Perception/AISense_Hearing.h"

void UParanormalNoiseEmitter::EmitNoise(const UObject* WorldContextObject, AActor* Source, FVector Location, float Loudness, AActor* NoiseInstigator, float MaxRange)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;

	// Sunucu-yetkili: client'ta AI perception beslenmez (yaratık AI'ı zaten yalnızca sunucuda)
	if (!World || World->GetNetMode() == NM_Client || Loudness <= 0.f)
	{
		return;
	}

	// Instigator verilmediyse kaynağın kendisi sorumlu sayılır (örn. kendi kendine devrilen prop)
	AActor* EffectiveInstigator = NoiseInstigator ? NoiseInstigator : Source;

	UAISense_Hearing::ReportNoiseEvent(World, Location, Loudness, EffectiveInstigator, MaxRange, NAME_None);
}
