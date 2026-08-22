// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UCanvasPanel;
class UVerticalBox;
class UHorizontalBox;
class UBorder;
class UButton;
class UTextBlock;
class AHeadPreviewActor;

// Oyunun ana menüsü: OYNA / KİŞİSELLEŞTİR / ÇIKIŞ. "Kişiselleştir" aynı widget'ın
// ikinci paneline geçer (kafa seçimi); OYNA oyun haritasını açar.
//
// Görsel ağaç TAMAMEN KODDAN kurulur — projedeki UPlayerHealthBarWidget ile aynı
// desen: WBP oluşturmak zorunlu değildir, isteyen bundan BP türetip renk/punto/
// harita adını Details'ten ezer.
//
// Kafa seçimi anında GameInstance'a yazılır ve diske kaydedilir (bkz.
// UParanormalGameInstance::SetSelectedHeadId), aynı anda sahnedeki AHeadPreviewActor
// güncellenir — yani menüde gördüğün kafa, oyuna girdiğinde takılı olan kafadır.
UCLASS()
class PARANORMALCLEANERS_API UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// --- AYARLAR (BP alt sınıfı ezebilir) ---

	// OYNA'ya basınca açılacak harita. Sadece harita ADI yeter (ör. Lvl_FirstPerson).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu")
	FName GameLevelName = TEXT("Lvl_FirstPerson");

	// Üstteki başlık
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu")
	FText TitleLabel = FText::FromString(TEXT("PARANORMAL CLEANERS"));

	// Menü zemininin rengi (koyu, hafif şeffaf: arkadaki 3B manken görünsün)
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style")
	FLinearColor PanelColor = FLinearColor(0.02f, 0.02f, 0.03f, 0.72f);

	// Buton zemin/üzerine gelme renkleri
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style")
	FLinearColor ButtonColor = FLinearColor(0.08f, 0.08f, 0.10f, 0.95f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style")
	FLinearColor ButtonHoveredColor = FLinearColor(0.85f, 0.30f, 0.12f, 0.95f);

	// Yazı rengi (kırık beyaz — HUD ile aynı dil)
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style")
	FLinearColor TextColor = FLinearColor(0.92f, 0.92f, 0.86f, 1.f);

	// Menü panelinin genişliği (px)
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style")
	float PanelWidth = 420.f;

	// Menü panelinin ekrandaki YATAY konumu (0 = sol kenar, 1 = sağ kenar).
	// Varsayılan solda: sağ tarafta 3B manken için yer kalsın.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Main Menu|Style", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PanelHorizontalAnchor = 0.18f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// Menüden çıkarken oyun input'unu GERİ VERİR.
	//
	// NEDEN AYRI BİR FONKSİYON: FInputModeUIOnly yalnızca PlayerController'ı değil,
	// UGameViewportClient'ı da değiştirir (SetIgnoreInput(true) + mouse capture kapalı).
	// Viewport client GameInstance'a bağlıdır ve HARİTA GEÇİŞİNDE YOK OLMAZ — yok olan
	// PlayerController'dır. Yeni harita yeni bir PlayerController'la açılır ama viewport
	// hâlâ "input'u yok say" durumundadır: karakter yürümez, kamera dönmez. Bunu kimse
	// kendiliğinden sıfırlamaz, açıkça geri almak gerekir.
	void RestoreGameInput();

	// --- BUTON KANCALARI ---

	UFUNCTION()
	void HandlePlayClicked();

	UFUNCTION()
	void HandleCustomizeClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandlePrevHeadClicked();

	UFUNCTION()
	void HandleNextHeadClicked();

	// Listede Delta kadar ilerler (sarmalı: sondan sonra başa döner), seçimi kaydeder,
	// önizlemeyi ve yazıyı günceller
	void CycleHead(int32 Delta);

	// Seçili kafanın adını ekrana yazar
	void RefreshHeadLabel();

	// Sahnedeki mankeni bulur (yoksa nullptr)
	AHeadPreviewActor* FindPreviewActor() const;

	// Hangi panel görünecek: menü mü kişiselleştirme mi
	void ShowCustomizePanel(bool bShowCustomize);

	// Ortak buton üretici: aynı stil, aynı punto, aynı boşluk
	UButton* MakeMenuButton(const FText& Label, UVerticalBox* Parent, float FontSize = 20.f);

	// --- KOD-KURULU AĞAÇ ---

	UPROPERTY(Transient)
	UCanvasPanel* RootCanvas = nullptr;

	UPROPERTY(Transient)
	UBorder* PanelBorder = nullptr;

	UPROPERTY(Transient)
	UVerticalBox* PanelColumn = nullptr;

	UPROPERTY(Transient)
	UTextBlock* TitleText = nullptr;

	// Ana menü paneli
	UPROPERTY(Transient)
	UVerticalBox* MenuBox = nullptr;

	UPROPERTY(Transient)
	UButton* PlayButton = nullptr;

	UPROPERTY(Transient)
	UButton* CustomizeButton = nullptr;

	UPROPERTY(Transient)
	UButton* QuitButton = nullptr;

	// Kişiselleştirme paneli
	UPROPERTY(Transient)
	UVerticalBox* CustomizeBox = nullptr;

	UPROPERTY(Transient)
	UTextBlock* HeadNameText = nullptr;

	UPROPERTY(Transient)
	UButton* PrevHeadButton = nullptr;

	UPROPERTY(Transient)
	UButton* NextHeadButton = nullptr;

	UPROPERTY(Transient)
	UButton* BackButton = nullptr;
};
