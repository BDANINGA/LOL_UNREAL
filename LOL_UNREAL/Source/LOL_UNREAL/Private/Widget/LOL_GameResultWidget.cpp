#include "Widget/LOL_GameResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

ULOL_GameResultWidget::ULOL_GameResultWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Victory(TEXT("/Game/UI/victory_defeat/victory.victory"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Defeat(TEXT("/Game/UI/victory_defeat/defeat.defeat"));
	VictoryTexture = Victory.Object;
	DefeatTexture = Defeat.Object;
}

void ULOL_GameResultWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Visible);
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.5f));
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackdropSlot->SetOffsets(FMargin(0.f));

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	UCanvasPanelSlot* ImageSlot = Root->AddChildToCanvas(Scale);
	ImageSlot->SetAnchors(FAnchors(0.18f, 0.12f, 0.82f, 0.73f));
	ImageSlot->SetOffsets(FMargin(0.f));
	ResultImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ResultImage"));
	Scale->SetContent(ResultImage);

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrushColor(FLinearColor(0.72f, 0.46f, 0.14f));
	Frame->SetPadding(FMargin(2.f));
	UCanvasPanelSlot* ButtonSlot = Root->AddChildToCanvas(Frame);
	ButtonSlot->SetAnchors(FAnchors(0.5f, 0.77f));
	ButtonSlot->SetAlignment(FVector2D(0.5f, 0.f));
	ButtonSlot->SetSize(FVector2D(180.f, 46.f));

	ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ContinueButton"));
	ContinueButton->SetBackgroundColor(FLinearColor(0.095f, 0.19f, 0.22f));
	ContinueButton->OnClicked.AddDynamic(this, &ThisClass::HandleContinue);
	Frame->SetContent(ContinueButton);
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(NSLOCTEXT("GameResult", "Continue", "계속"));
	Label->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.89f, 0.66f)));
	ContinueButton->SetContent(Label);
}

void ULOL_GameResultWidget::FocusContinue()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->bShowMouseCursor = true;
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(ContinueButton->TakeWidget());
		PC->SetInputMode(Mode);
		ContinueButton->SetUserFocus(PC);
	}
}

void ULOL_GameResultWidget::HandleContinue()
{
	OnContinue.ExecuteIfBound();
}

void ULOL_GameResultWidget::SetVictory(bool bVictory)
{
	if (ResultImage)
	{
		ResultImage->SetBrushFromTexture(bVictory ? VictoryTexture : DefeatTexture, true);
	}
}
