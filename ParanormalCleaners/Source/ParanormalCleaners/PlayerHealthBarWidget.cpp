// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayerHealthBarWidget.h"
#include "HealthComponent.h"
#include "StaminaComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UPlayerHealthBarWidget::RebuildWidget()
{
	// Ağaç yalnızca bir kez kurulur; RebuildWidget birden çok kez çağrılabilir
	// (viewport'a ekleme, yeniden yapılandırma) — ikinci çağrıda mevcut ağaç korunur.
	if (!RootCanvas && WidgetTree)
	{
		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// Sütun düzeni (v4): üstte can satırı, altında enerji şeridi. Köşe hizalaması
		// artık bu sütun üzerinden yapılır; yeni HUD şeritleri de buraya eklenir.
		HUDRows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HUDRows"));

		// Satır düzeni: [ sayı ] [ şerit ] — sayı barın SOLUNDA ki satır büyüyünce
		// ekran kenarına değil ekran içine doğru uzasın (sağ kenar sabit kalır)
		BarRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BarRow"));

		if (bShowHealthNumber)
		{
			HealthText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HealthText"));
			// Motorun kendi fontu (Roboto Bold) — projeye font asset'i eklemeden okunur tipografi
			HealthText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(NumberFontSize)));
			HealthText->SetColorAndOpacity(FSlateColor(HealthyColor));
			// Hafif gölge: açık zeminlerde de sayı kaybolmasın
			HealthText->SetShadowOffset(FVector2D(1.f, 1.f));
			HealthText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f));
			HealthText->SetVisibility(ESlateVisibility::HitTestInvisible);

			if (UHorizontalBoxSlot* TextSlot = BarRow->AddChildToHorizontalBox(HealthText))
			{
				TextSlot->SetVerticalAlignment(VAlign_Center);
				TextSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			}
		}

		// SizeBox: barın piksel boyutunu sabitler — çözünürlük değişse de bar
		// "ince şerit" kalır, ekranla birlikte büyüyüp görüşü kapatmaz
		BarSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BarSizeBox"));
		BarSizeBox->SetWidthOverride(BarWidth);
		BarSizeBox->SetHeightOverride(BarHeight);

		HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));

		// Stil koddan: yuvarlatılmış (hap biçimli) silik zemin + 1px kontur + düz dolum.
		// EnableFillAnimation = Slate, percent değişimini kendisi yumuşatır —
		// biz Tick yazmadan bar akıcı biçimde dolar/boşalır.
		FProgressBarStyle BarStyle;
		BarStyle.SetBackgroundImage(FSlateRoundedBoxBrush(BackgroundColor, BarHeight * 0.5f, OutlineColor, 1.f));
		BarStyle.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, BarHeight * 0.5f));
		BarStyle.SetEnableFillAnimation(true);
		HealthBar->SetWidgetStyle(BarStyle);
		HealthBar->SetFillColorAndOpacity(HealthyColor);
		HealthBar->SetPercent(1.f);
		// Barın kendisi tıklama/odak almasın; oyun input'una görünmez kalsın
		HealthBar->SetVisibility(ESlateVisibility::HitTestInvisible);

		BarSizeBox->AddChild(HealthBar);

		if (UHorizontalBoxSlot* BarSlot = BarRow->AddChildToHorizontalBox(BarSizeBox))
		{
			// Sayının puntosu şeritten yüksek: dikey ortalama ikisini aynı eksene oturtur
			BarSlot->SetVerticalAlignment(VAlign_Center);
		}

		HUDRows->AddChildToVerticalBox(BarRow);

		// --- Enerji şeridi (v4): can şeridinin hemen altında, açık mavi, daha ince ---
		StaminaSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StaminaSizeBox"));
		// Genişlik can şeridiyle AYNI: sağ kenarlar zaten hizalı, sol kenarlar da
		// hizalanınca ikili tek bir "panel" gibi okunur
		StaminaSizeBox->SetWidthOverride(BarWidth);
		StaminaSizeBox->SetHeightOverride(StaminaBarHeight);

		StaminaBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("StaminaBar"));

		FProgressBarStyle StaminaStyle;
		StaminaStyle.SetBackgroundImage(FSlateRoundedBoxBrush(BackgroundColor, StaminaBarHeight * 0.5f, OutlineColor, 1.f));
		StaminaStyle.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, StaminaBarHeight * 0.5f));
		StaminaStyle.SetEnableFillAnimation(true);
		StaminaBar->SetWidgetStyle(StaminaStyle);
		StaminaBar->SetFillColorAndOpacity(StaminaColor);
		StaminaBar->SetPercent(1.f);
		StaminaBar->SetVisibility(ESlateVisibility::HitTestInvisible);

		StaminaSizeBox->AddChild(StaminaBar);

		if (UVerticalBoxSlot* StaminaSlot = HUDRows->AddChildToVerticalBox(StaminaSizeBox))
		{
			// Sağa yasla: can satırının başındaki sayı yüzünden satırlar farklı
			// genişlikte — şeritlerin SAĞ kenarları aynı hizada kalmalı
			StaminaSlot->SetHorizontalAlignment(HAlign_Right);
			StaminaSlot->SetPadding(FMargin(0.f, StaminaBarSpacing, 0.f, 0.f));
		}

		// Sağ-üst hizalama: anchor (1, 0) + alignment (1, 0) → sütunun SAĞ kenarı
		// ekran kenarından RightMargin içeride sabitlenir, her çözünürlükte köşede durur
		if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(HUDRows))
		{
			CanvasSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
			CanvasSlot->SetAlignment(FVector2D(1.f, 0.f));
			CanvasSlot->SetPosition(FVector2D(-RightMargin, TopMargin));
			CanvasSlot->SetAutoSize(true);
		}

		// --- Nişangâh (v5): ekranın TAM ortasında beyaz nokta ---
		if (bShowCrosshair)
		{
			Crosshair = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Crosshair"));

			// Yarıçap = çapın yarısı → yuvarlatılmış kutu tam DAİREYE dönüşür.
			// Şeritlerdeki FSlateRoundedBoxBrush deseninin aynısı, ek doku gerekmez.
			FSlateBrush DotBrush = FSlateRoundedBoxBrush(
				CrosshairColor, CrosshairSize * 0.5f,
				CrosshairOutlineColor, CrosshairOutlineThickness);
			DotBrush.ImageSize = FVector2D(CrosshairSize, CrosshairSize);
			Crosshair->SetBrush(DotBrush);
			// Nişangâh input'a görünmez: fare/odak asla ona takılmaz
			Crosshair->SetVisibility(ESlateVisibility::HitTestInvisible);

			// anchor (0.5, 0.5) + alignment (0.5, 0.5) + konum (0, 0) →
			// noktanın MERKEZİ viewport'un merkezine oturur, her çözünürlükte
			if (UCanvasPanelSlot* DotSlot = RootCanvas->AddChildToCanvas(Crosshair))
			{
				DotSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
				DotSlot->SetAlignment(FVector2D(0.5f, 0.5f));
				DotSlot->SetPosition(FVector2D::ZeroVector);
				DotSlot->SetSize(FVector2D(CrosshairSize, CrosshairSize));
			}
		}
	}

	return Super::RebuildWidget();
}

void UPlayerHealthBarWidget::InitializeHealthBar(UHealthComponent* InHealthComp)
{
	// Yeniden bağlanma güvenliği: eski kaynağın bağını çöz (respawn/pawn değişimi)
	if (BoundHealthComp)
	{
		BoundHealthComp->OnHealthChanged.RemoveDynamic(this, &UPlayerHealthBarWidget::HandleHealthChanged);
		BoundHealthComp = nullptr;
	}

	if (!InHealthComp)
	{
		return;
	}

	BoundHealthComp = InHealthComp;
	BoundHealthComp->OnHealthChanged.AddDynamic(this, &UPlayerHealthBarWidget::HandleHealthChanged);

	// İlk boyama: event beklemeden mevcut değeri bas (spawn'da bar boş görünmesin)
	RefreshBar(BoundHealthComp->GetHealth(), BoundHealthComp->MaxHealth);
}

void UPlayerHealthBarWidget::InitializeStaminaBar(UStaminaComponent* InStaminaComp)
{
	// Yeniden bağlanma güvenliği: eski kaynağın bağını çöz (respawn/pawn değişimi)
	if (BoundStaminaComp)
	{
		BoundStaminaComp->OnStaminaChanged.RemoveDynamic(this, &UPlayerHealthBarWidget::HandleStaminaChanged);
		BoundStaminaComp = nullptr;
	}

	if (!InStaminaComp)
	{
		return;
	}

	BoundStaminaComp = InStaminaComp;
	BoundStaminaComp->OnStaminaChanged.AddDynamic(this, &UPlayerHealthBarWidget::HandleStaminaChanged);

	// İlk boyama: event beklemeden mevcut değeri bas
	RefreshStaminaBar(BoundStaminaComp->GetStamina(), BoundStaminaComp->MaxStamina);
}

void UPlayerHealthBarWidget::NativeDestruct()
{
	if (BoundHealthComp)
	{
		BoundHealthComp->OnHealthChanged.RemoveDynamic(this, &UPlayerHealthBarWidget::HandleHealthChanged);
		BoundHealthComp = nullptr;
	}

	if (BoundStaminaComp)
	{
		BoundStaminaComp->OnStaminaChanged.RemoveDynamic(this, &UPlayerHealthBarWidget::HandleStaminaChanged);
		BoundStaminaComp = nullptr;
	}

	Super::NativeDestruct();
}

void UPlayerHealthBarWidget::HandleHealthChanged(UHealthComponent* HealthComp, float NewHealth, float MaxHealth)
{
	RefreshBar(NewHealth, MaxHealth);
}

void UPlayerHealthBarWidget::RefreshBar(float NewHealth, float MaxHealth)
{
	if (!HealthBar)
	{
		return;
	}

	const float Percent = MaxHealth > 0.f ? FMath::Clamp(NewHealth / MaxHealth, 0.f, 1.f) : 0.f;
	HealthBar->SetPercent(Percent);

	// Eşik rengi: sessiz beyaz → kehribar → kırmızı. Renk yalnızca event anında
	// değişir; ara değer hesaplayan bir Tick yok.
	const FLinearColor FillColor =
		Percent <= CriticalThreshold ? CriticalColor :
		Percent <= WarningThreshold ? WarningColor :
		HealthyColor;
	HealthBar->SetFillColorAndOpacity(FillColor);

	// Sayı şeritle aynı eşik rengini giyer — tek bakışta aynı bilgiyi söylerler.
	// CeilToInt: 0 < can < 1 aralığı "0" göstermesin (yaşıyorsan sayı da yaşasın)
	if (HealthText)
	{
		HealthText->SetText(FText::AsNumber(FMath::CeilToInt(FMath::Max(NewHealth, 0.f))));
		HealthText->SetColorAndOpacity(FSlateColor(FillColor));
	}
}

void UPlayerHealthBarWidget::HandleStaminaChanged(UStaminaComponent* InStaminaComp, float NewStamina, float MaxStamina)
{
	RefreshStaminaBar(NewStamina, MaxStamina);
}

void UPlayerHealthBarWidget::RefreshStaminaBar(float NewStamina, float MaxStamina)
{
	if (!StaminaBar)
	{
		return;
	}

	const float Percent = MaxStamina > 0.f ? FMath::Clamp(NewStamina / MaxStamina, 0.f, 1.f) : 0.f;
	StaminaBar->SetPercent(Percent);

	// Tükenme kilidi sürerken soluk gri-mavi: "koşamazsın" bilgisi renkle verilir,
	// kilit açılınca (MinStaminaToSprint doldu) açık maviye döner
	const bool bLocked = BoundStaminaComp && BoundStaminaComp->IsExhausted();
	StaminaBar->SetFillColorAndOpacity(bLocked ? StaminaExhaustedColor : StaminaColor);
}
