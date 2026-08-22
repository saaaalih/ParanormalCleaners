// Fill out your copyright notice in the Description page of Project Settings.

#include "MainMenuWidget.h"
#include "ParanormalGameInstance.h"
#include "PlayerHeadTypes.h"
#include "HeadPreviewActor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/PlayerController.h"

TSharedRef<SWidget> UMainMenuWidget::RebuildWidget()
{
	// UserWidget VARSAYILAN OLARAK odaklanamaz. NativeConstruct'ta kurduğumuz
	// FInputModeUIOnly ise odaklanacak bir widget ister; odaklanamayan bir widget
	// verilirse motor her menü açılışında "Attempting to focus Non-Focusable widget"
	// hatası basar ve klavye odağı hiçbir yere oturmaz. Bayrak Super::RebuildWidget'tan
	// ÖNCE set edilmeli: alttaki SObjectWidget orada, bu değere bakılarak yaratılıyor.
	SetIsFocusable(true);

	// Ağaç bir kez kurulur (aynı sözleşme: bkz. UPlayerHealthBarWidget::RebuildWidget)
	if (!RootCanvas && WidgetTree)
	{
		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// Panel: koyu, hafif şeffaf zemin. Şeffaflık bilinçli — arkadaki 3B manken
		// (AHeadPreviewActor) menünün içinden görünsün.
		PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelBorder"));
		PanelBorder->SetBrushColor(PanelColor);
		PanelBorder->SetPadding(FMargin(28.f, 26.f));

		USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
		PanelSize->SetWidthOverride(PanelWidth);

		PanelColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PanelColumn"));

		// --- Başlık ---
		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
		TitleText->SetText(TitleLabel);
		TitleText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 28));
		TitleText->SetColorAndOpacity(FSlateColor(TextColor));
		TitleText->SetShadowOffset(FVector2D(2.f, 2.f));
		TitleText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
		TitleText->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* TitleSlot = PanelColumn->AddChildToVerticalBox(TitleText))
		{
			TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 26.f));
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
		}

		// --- Ana menü paneli ---
		MenuBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuBox"));
		PlayButton = MakeMenuButton(FText::FromString(TEXT("OYNA")), MenuBox);
		CustomizeButton = MakeMenuButton(FText::FromString(TEXT("KİŞİSELLEŞTİR")), MenuBox);
		QuitButton = MakeMenuButton(FText::FromString(TEXT("ÇIKIŞ")), MenuBox);
		PanelColumn->AddChildToVerticalBox(MenuBox);

		// --- Kişiselleştirme paneli (başlangıçta gizli) ---
		CustomizeBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CustomizeBox"));

		// [ < ]  Kafa Adı  [ > ]
		UHorizontalBox* HeadRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeadRow"));

		PrevHeadButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PrevHeadButton"));
		NextHeadButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("NextHeadButton"));

		FButtonStyle ArrowStyle;
		ArrowStyle.SetNormal(FSlateRoundedBoxBrush(ButtonColor, 6.f));
		ArrowStyle.SetHovered(FSlateRoundedBoxBrush(ButtonHoveredColor, 6.f));
		ArrowStyle.SetPressed(FSlateRoundedBoxBrush(ButtonHoveredColor * 0.8f, 6.f));

		auto BuildArrow = [this, &ArrowStyle](UButton* Button, const TCHAR* Glyph)
		{
			Button->SetStyle(ArrowStyle);
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(Glyph));
			Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 22));
			Label->SetColorAndOpacity(FSlateColor(TextColor));
			Label->SetJustification(ETextJustify::Center);
			Button->AddChild(Label);
		};

		BuildArrow(PrevHeadButton, TEXT("<"));
		BuildArrow(NextHeadButton, TEXT(">"));

		HeadNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HeadNameText"));
		HeadNameText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 20));
		HeadNameText->SetColorAndOpacity(FSlateColor(TextColor));
		HeadNameText->SetJustification(ETextJustify::Center);

		if (UHorizontalBoxSlot* PrevSlot = HeadRow->AddChildToHorizontalBox(PrevHeadButton))
		{
			PrevSlot->SetVerticalAlignment(VAlign_Center);
			PrevSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}
		if (UHorizontalBoxSlot* NameSlot = HeadRow->AddChildToHorizontalBox(HeadNameText))
		{
			// İsim ortadaki tüm boşluğu doldursun ki oklar kenarlarda sabit kalsın
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
			NameSlot->SetHorizontalAlignment(HAlign_Center);
		}
		if (UHorizontalBoxSlot* NextSlot = HeadRow->AddChildToHorizontalBox(NextHeadButton))
		{
			NextSlot->SetVerticalAlignment(VAlign_Center);
			NextSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		}

		if (UVerticalBoxSlot* RowSlot = CustomizeBox->AddChildToVerticalBox(HeadRow))
		{
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
		}

		BackButton = MakeMenuButton(FText::FromString(TEXT("GERİ")), CustomizeBox);

		PanelColumn->AddChildToVerticalBox(CustomizeBox);

		PanelSize->AddChild(PanelColumn);
		PanelBorder->AddChild(PanelSize);
		RootCanvas->AddChild(PanelBorder);

		// Paneli dikeyde ortala, yatayda ayarlanabilir noktaya koy (varsayılan solda)
		if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(PanelBorder->Slot))
		{
			PanelSlot->SetAnchors(FAnchors(PanelHorizontalAnchor, 0.5f));
			PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PanelSlot->SetAutoSize(true);
		}

		// Tıklama kancaları
		PlayButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandlePlayClicked);
		CustomizeButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleCustomizeClicked);
		QuitButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);
		BackButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleBackClicked);
		PrevHeadButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandlePrevHeadClicked);
		NextHeadButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleNextHeadClicked);
	}

	return Super::RebuildWidget();
}

UButton* UMainMenuWidget::MakeMenuButton(const FText& Label, UVerticalBox* Parent, float FontSize)
{
	if (!WidgetTree || !Parent)
	{
		return nullptr;
	}

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	// Hap biçimli koyu zemin, üzerine gelince turuncu — korku oyununun sıcak vurgu rengi
	FButtonStyle Style;
	Style.SetNormal(FSlateRoundedBoxBrush(ButtonColor, 8.f));
	Style.SetHovered(FSlateRoundedBoxBrush(ButtonHoveredColor, 8.f));
	Style.SetPressed(FSlateRoundedBoxBrush(ButtonHoveredColor * 0.8f, 8.f));
	Button->SetStyle(Style);

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(Label);
	Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(FontSize)));
	Text->SetColorAndOpacity(FSlateColor(TextColor));
	Text->SetJustification(ETextJustify::Center);
	Button->AddChild(Text);

	if (UVerticalBoxSlot* ButtonSlot = Parent->AddChildToVerticalBox(Button))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 6.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	return Button;
}

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Menü ekranında fare imleci ve UI odağı: oyun input'u burada çalışmaz
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(true);

		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
	}

	ShowCustomizePanel(false);
	RefreshHeadLabel();
}

void UMainMenuWidget::NativeDestruct()
{
	// Menü hangi yoldan kapanırsa kapansın (OYNA, harita geçişi, PIE sonu) input
	// oyuna geri döner. HandlePlayClicked zaten çağırıyor; bu ikinci emniyet, ileride
	// menüyü başka bir yoldan kapatan biri aynı tuzağa düşmesin diye.
	RestoreGameInput();

	Super::NativeDestruct();
}

void UMainMenuWidget::RestoreGameInput()
{
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	// İmleci kaldır ve viewport'u "oyun input'u" moduna al. FInputModeGameOnly
	// içeride SetIgnoreInput(false) + CapturePermanently yapar — UI moduna geçerken
	// bozulan tam olarak bu ikisidir.
	PC->SetShowMouseCursor(false);
	PC->SetInputMode(FInputModeGameOnly());
}

void UMainMenuWidget::ShowCustomizePanel(bool bShowCustomize)
{
	if (MenuBox)
	{
		MenuBox->SetVisibility(bShowCustomize ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (CustomizeBox)
	{
		CustomizeBox->SetVisibility(bShowCustomize ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UMainMenuWidget::HandlePlayClicked()
{
	if (GameLevelName.IsNone())
	{
		return;
	}

	// Input'u oyuna geri ver — bkz. RestoreGameInput. Bu satır olmadan harita açılır,
	// karakter doğar, HUD gelir ama hiçbir tuş işlemez.
	RestoreGameInput();

	// Seçim GameInstance'ta ve diskte zaten duruyor; harita açılınca karakter
	// PushLocalHeadSelection ile onu sunucuya bildirir.
	UGameplayStatics::OpenLevel(this, GameLevelName);
}

void UMainMenuWidget::HandleCustomizeClicked()
{
	ShowCustomizePanel(true);
	RefreshHeadLabel();

	// Panele girerken manken güncel seçimi göstersin
	if (AHeadPreviewActor* Preview = FindPreviewActor())
	{
		Preview->ShowSelectedHead();
	}
}

void UMainMenuWidget::HandleBackClicked()
{
	ShowCustomizePanel(false);
}

void UMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UMainMenuWidget::HandlePrevHeadClicked()
{
	CycleHead(-1);
}

void UMainMenuWidget::HandleNextHeadClicked()
{
	CycleHead(1);
}

void UMainMenuWidget::CycleHead(int32 Delta)
{
	UParanormalGameInstance* GI = UParanormalGameInstance::Get(this);
	UPlayerHeadDataAsset* Data = GI ? GI->GetHeadData() : nullptr;
	if (!Data || Data->Heads.Num() == 0)
	{
		return;
	}

	// Listede sarmalı gezinme: sondan sonra başa döner
	const int32 Count = Data->Heads.Num();
	const int32 Current = Data->IndexOfHead(GI->GetSelectedHeadId());
	const int32 NextIndex = ((Current + Delta) % Count + Count) % Count;

	const FName NewHeadId = Data->Heads[NextIndex].HeadId;

	// Seçim ANINDA kaydedilir: oyuncu "kaydet"e basmayı unutup oyuna giremez
	GI->SetSelectedHeadId(NewHeadId);

	if (AHeadPreviewActor* Preview = FindPreviewActor())
	{
		Preview->ShowHead(NewHeadId);
	}

	RefreshHeadLabel();
}

void UMainMenuWidget::RefreshHeadLabel()
{
	if (!HeadNameText)
	{
		return;
	}

	UParanormalGameInstance* GI = UParanormalGameInstance::Get(this);
	const FHeadDefinition* HeadDef = GI ? GI->GetSelectedHeadDefinition() : nullptr;

	if (!HeadDef)
	{
		// Liste hiç atanmamışsa kullanıcıyı karanlıkta bırakma
		HeadNameText->SetText(FText::FromString(TEXT("(kafa listesi atanmadı)")));
		return;
	}

	HeadNameText->SetText(HeadDef->DisplayName.IsEmpty()
		? FText::FromName(HeadDef->HeadId)
		: HeadDef->DisplayName);
}

AHeadPreviewActor* UMainMenuWidget::FindPreviewActor() const
{
	return Cast<AHeadPreviewActor>(UGameplayStatics::GetActorOfClass(this, AHeadPreviewActor::StaticClass()));
}
