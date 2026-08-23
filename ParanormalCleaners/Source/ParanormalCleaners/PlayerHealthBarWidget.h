// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerHealthBarWidget.generated.h"

class UHealthComponent;
class UStaminaComponent;
class UCanvasPanel;
class UVerticalBox;
class UHorizontalBox;
class USizeBox;
class UProgressBar;
class UTextBlock;
class UImage;

// Oyuncunun SAĞ ÜST köşedeki minimalist durum şeritleri: can (sayı + şerit) ve
// hemen altında sprint enerjisi (açık mavi, daha ince şerit).
// Görsel ağaç TAMAMEN koddan kurulur
// (WBP zorunlu değil) — böylece widget, editörde el işi gerektirmeden çalışır;
// isteyen tasarımcı bundan BP türetip Details'ten renk/boyut ayarlarını ezebilir.
//
// Güncelleme modeli EVENT-DRIVEN'dır: Tick YOK. Bar yalnızca
// UHealthComponent::OnHealthChanged tetiklendiğinde kendini yeniler; can
// değişmediği karelerde widget'a hiç dokunulmaz. Yumuşak dolum geçişi bizim
// kodumuz değil, Slate'in kendi EnableFillAnimation'ı ile sağlanır (bedava).
UCLASS()
class PARANORMALCLEANERS_API UPlayerHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Barı can kaynağına bağlar ve mevcut değerle ilk boyamayı yapar.
	// Widget'ı üreten yer (AParanormalCharacter) çağırır; tekrar çağrılırsa
	// eski bağ çözülüp yenisi kurulur (respawn'da pawn değişimi için güvenli).
	UFUNCTION(BlueprintCallable, Category = "Health Bar")
	void InitializeHealthBar(UHealthComponent* InHealthComp);

	// Enerji şeridini stamina kaynağına bağlar (can barıyla aynı sözleşme:
	// event-driven, tekrar çağrı güvenli, ilk boyama anında)
	UFUNCTION(BlueprintCallable, Category = "Health Bar")
	void InitializeStaminaBar(UStaminaComponent* InStaminaComp);

	// --- GÖRÜNÜM AYARLARI (BP alt sınıfı Details'ten ezebilir) ---

	// Bar genişliği (px). v3: 180 gözle seçilmesi zor bulundu → 260'a çıkarıldı;
	// köşede hâlâ mütevazı ama artık tek bakışta okunuyor
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	float BarWidth = 260.f;

	// Bar yüksekliği (px). v3: 6 → 10; "ince şerit" kimliği korunarak kalınlaştırıldı
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	float BarHeight = 10.f;

	// Ekranın SAĞ kenarından içeri boşluk (px)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	float RightMargin = 28.f;

	// Ekranın ÜST kenarından aşağı boşluk (px)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	float TopMargin = 26.f;

	// Barın solunda güncel can değerini sayı olarak göster (anlaşılırlık için);
	// kapatılırsa yalnızca şerit kalır
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	bool bShowHealthNumber = true;

	// Sayısal değerin punto boyutu (v3: 11 → 16, okunurluk)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Layout")
	float NumberFontSize = 16.f;

	// --- ENERJİ ŞERİDİ (v4) ---

	// Enerji şeridi kalınlığı (px): candan ince — ikincil kaynak olduğu bir bakışta belli olsun
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Stamina")
	float StaminaBarHeight = 6.f;

	// Can şeridi ile enerji şeridi arasındaki dikey boşluk (px)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Stamina")
	float StaminaBarSpacing = 5.f;

	// Enerji dolum rengi: açık mavi
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Stamina")
	FLinearColor StaminaColor = FLinearColor(0.45f, 0.78f, 1.f, 0.95f);

	// Tükenme kilidi (bExhausted) sürerken enerji şeridinin soluk/gri-mavi rengi —
	// "şu an koşamazsın" bilgisini renkle söyler, ek ikon/yazı gerekmez
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Stamina")
	FLinearColor StaminaExhaustedColor = FLinearColor(0.35f, 0.42f, 0.5f, 0.85f);

	// Sağlıklı dolum rengi: hafif kırık beyaz — korku atmosferinde cırtlak
	// yeşil/kırmızı HUD yerine sessiz, desatüre bir şerit
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors")
	FLinearColor HealthyColor = FLinearColor(0.92f, 0.92f, 0.86f, 0.9f);

	// WarningThreshold altına inince dolum bu renge döner (kehribar)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors")
	FLinearColor WarningColor = FLinearColor(0.95f, 0.65f, 0.15f, 0.95f);

	// CriticalThreshold altına inince dolum bu renge döner (kan kırmızısı)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors")
	FLinearColor CriticalColor = FLinearColor(0.85f, 0.12f, 0.1f, 1.f);

	// Barın arka şeridi: silik koyu zemin — boş kısım okunabilsin ama
	// ekranda "kutu" hissi yaratmasın
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors")
	FLinearColor BackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.45f);

	// Zeminin 1px'lik konturu: barı açık zeminlerde de okunur kılar,
	// köşe yerleşimine derli toplu "çerçeveli" bir görünüm verir
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors")
	FLinearColor OutlineColor = FLinearColor(1.f, 1.f, 1.f, 0.18f);

	// Can oranı (0..1) bu değerin altındaysa WarningColor kullanılır
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WarningThreshold = 0.6f;

	// Can oranı (0..1) bu değerin altındaysa CriticalColor kullanılır
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Colors", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CriticalThreshold = 0.3f;

	// --- NİŞANGÂH (v5) ---
	// Ekranın TAM ortasındaki beyaz nokta. Şeritlerden bağımsızdır: hiçbir kaynağa
	// bağlı değil, event almaz, sadece kurulur ve durur.

	// Nişangâhı göster (kapatılırsa hiç kurulmaz, ekrana bir şey eklenmez)
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Crosshair")
	bool bShowCrosshair = true;

	// Noktanın çapı (px). Sabit piksel: çözünürlük değişince nokta büyüyüp
	// görüşü kapatmasın, HUD şeritleriyle aynı mantık
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Crosshair", meta = (ClampMin = "1.0"))
	float CrosshairSize = 10.f;

	// Nokta rengi
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Crosshair")
	FLinearColor CrosshairColor = FLinearColor(1.f, 1.f, 1.f, 0.95f);

	// Noktanın konturu: beyaz nokta AÇIK zeminde (gökyüzü, açık renk duvar)
	// kaybolur — ince koyu halka her zeminde okunur kılar
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Crosshair")
	FLinearColor CrosshairOutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	// Kontur kalınlığı (px); 0 = konturu kapat
	UPROPERTY(EditDefaultsOnly, Category = "Health Bar|Crosshair", meta = (ClampMin = "0.0"))
	float CrosshairOutlineThickness = 1.5f;

protected:
	// Görsel ağacı koddan kurar (Canvas > SizeBox > ProgressBar) ve Slate'e teslim eder
	virtual TSharedRef<SWidget> RebuildWidget() override;

	// Widget sökülürken delegate bağını çözer (ölü widget'a event sızmasın)
	virtual void NativeDestruct() override;

	// UHealthComponent::OnHealthChanged'e bağlanan tek güncelleme noktası
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* HealthComp, float NewHealth, float MaxHealth);

	// Yüzde + eşik rengini bara uygular; hem ilk boyama hem event akışı buradan geçer
	void RefreshBar(float NewHealth, float MaxHealth);

	// UStaminaComponent::OnStaminaChanged'e bağlanan tek güncelleme noktası
	UFUNCTION()
	void HandleStaminaChanged(UStaminaComponent* StaminaComp, float NewStamina, float MaxStamina);

	// Yüzde + kilit rengini (normal/exhausted) enerji şeridine uygular
	void RefreshStaminaBar(float NewStamina, float MaxStamina);

	// --- KOD-KURULU AĞAÇ REFERANSLARI ---

	UPROPERTY(Transient)
	UCanvasPanel* RootCanvas = nullptr;

	// Can satırı + enerji şeridini alt alta dizen sütun (köşe hizalaması bunun üzerinden)
	UPROPERTY(Transient)
	UVerticalBox* HUDRows = nullptr;

	// Sayı + can şeridini yan yana dizen satır
	UPROPERTY(Transient)
	UHorizontalBox* BarRow = nullptr;

	UPROPERTY(Transient)
	USizeBox* BarSizeBox = nullptr;

	UPROPERTY(Transient)
	UProgressBar* HealthBar = nullptr;

	// Güncel can değerini gösteren sayı (bShowHealthNumber kapalıysa hiç kurulmaz)
	UPROPERTY(Transient)
	UTextBlock* HealthText = nullptr;

	// Ekranın ortasındaki nişangâh noktası (bShowCrosshair kapalıysa hiç kurulmaz)
	UPROPERTY(Transient)
	UImage* Crosshair = nullptr;

	UPROPERTY(Transient)
	USizeBox* StaminaSizeBox = nullptr;

	UPROPERTY(Transient)
	UProgressBar* StaminaBar = nullptr;

	// Bağlı olduğumuz can kaynağı; NativeDestruct'ta bağı çözmek için tutulur
	UPROPERTY(Transient)
	UHealthComponent* BoundHealthComp = nullptr;

	// Bağlı olduğumuz enerji kaynağı; kilit (exhausted) rengi de buradan okunur
	UPROPERTY(Transient)
	UStaminaComponent* BoundStaminaComp = nullptr;
};
