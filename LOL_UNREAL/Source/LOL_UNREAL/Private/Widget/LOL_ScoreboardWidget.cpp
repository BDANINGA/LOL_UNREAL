#include "Widget/LOL_ScoreboardWidget.h"

#include "BaseChampion.h"
#include "LOL_GameState.h"
#include "LOL_PlayerController.h"
#include "LOL_PlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Component/LOL_StateComponent.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
    const FLinearColor Ink(.012f,.025f,.036f,.98f), Gold(.82f,.63f,.31f), White(.92f,.94f,.95f);
    const FLinearColor Muted(.59f,.68f,.72f), Blue(.24f,.69f,.87f), Red(.94f,.39f,.35f);
    constexpr float NameWidth = 245, ScoreWidth = 120, CSWidth = 65, ItemsWidth = 222;

    UBorder* Panel(UWidgetTree* Tree, FLinearColor Color, FMargin Padding, UWidget* Child)
    {
        auto* Border = Tree->ConstructWidget<UBorder>();
        Border->SetBrushColor(Color);
        Border->SetPadding(Padding);
        if (Child) Border->SetContent(Child);
        return Border;
    }

    UTextBlock* Label(UWidgetTree* Tree, const FString& Value, int32 Size, FLinearColor Color, bool Bold = false)
    {
        auto* Text = Tree->ConstructWidget<UTextBlock>();
        FSlateFontInfo Font = Text->GetFont();
        Font.Size = Size;
        Font.TypefaceFontName = Bold ? TEXT("Bold") : TEXT("Regular");
        Text->SetFont(Font);
        Text->SetText(FText::FromString(Value));
        Text->SetColorAndOpacity(Color);
        Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        return Text;
    }

    void Column(UWidgetTree* Tree, UHorizontalBox* Line, UWidget* Content, float Width, EHorizontalAlignment Align = HAlign_Left)
    {
        auto* Box = Tree->ConstructWidget<USizeBox>();
        Box->SetWidthOverride(Width);
        auto* Slot = CastChecked<USizeBoxSlot>(Box->AddChild(Content));
        Slot->SetHorizontalAlignment(Align);
        Slot->SetVerticalAlignment(VAlign_Center);
        Line->AddChildToHorizontalBox(Box)->SetVerticalAlignment(VAlign_Center);
    }

    UWidget* Icon(UWidgetTree* Tree, UTexture2D* Texture, float Size, const FString& Fallback = {})
    {
        auto* Box = Tree->ConstructWidget<USizeBox>();
        Box->SetWidthOverride(Size);
        Box->SetHeightOverride(Size);
        UWidget* Content = nullptr;
        if (Texture)
        {
            auto* Image = Tree->ConstructWidget<UImage>();
            Image->SetBrushFromTexture(Texture);
            Content = Image;
        }
        else if (!Fallback.IsEmpty())
        {
            auto* Text = Label(Tree, Fallback, 9, White);
            Text->SetAutoWrapText(true);
            Content = Text;
        }
        Box->SetContent(Panel(Tree, FLinearColor(.030f,.055f,.067f), FMargin(1), Content));
        return Box;
    }
}

void ULOL_ScoreboardWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    List = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* Frame = Panel(WidgetTree, FLinearColor(.33f,.27f,.16f), FMargin(1), Panel(WidgetTree, Ink, FMargin(14,10), List));
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    auto* Center = CastChecked<UScaleBoxSlot>(Scale->AddChild(Frame));
    Center->SetHorizontalAlignment(HAlign_Center);
    Center->SetVerticalAlignment(VAlign_Center);
    WidgetTree->RootWidget = Panel(WidgetTree, FLinearColor::Transparent, FMargin(14), Scale);
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void ULOL_ScoreboardWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Refresh();
    GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ULOL_ScoreboardWidget::Refresh, .25f, true);
}

void ULOL_ScoreboardWidget::NativeDestruct()
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
    Super::NativeDestruct();
}

void ULOL_ScoreboardWidget::Refresh()
{
    const auto* GS = GetWorld()->GetGameState();
    if (!GS) return;
    TArray<FRow> Next;
    TSet<const ABaseChampion*> Listed;
    auto Add = [&](const ALOL_PlayerState* PS, const ABaseChampion* Pawn)
    {
        uint8 Team = PS ? PS->TeamID : 0;
        if (Team != 1 && Team != 2 && Pawn)
        {
            Team = Pawn->StateComponent->HasStatusTag(LOLTags::Team_Red) ? 2 :
                   Pawn->StateComponent->HasStatusTag(LOLTags::Team_Blue) ? 1 : Pawn->TeamId + 1;
        }
        if (Team != 1 && Team != 2) return;
        FRow& Row = Next.AddDefaulted_GetRef();
        Row.Team = Team;
        if (PS)
        {
            Row.Player = PS->Nickname.IsEmpty() ? PS->GetPlayerName() : PS->Nickname;
            Row.Champion = PS->SelectedChampion == EChampionID::None ? TEXT("—") :
                StaticEnum<EChampionID>()->GetDisplayNameTextByValue(int64(PS->SelectedChampion)).ToString();
            Row.SortKey = FString::Printf(TEXT("P%010d"), PS->GetPlayerId());
            Row.Kills = PS->Kills; Row.Deaths = PS->Deaths; Row.Assists = PS->Assists; Row.CS = PS->MinionKills;
            Row.Items = PS->ScoreboardItems;
            Row.bLocal = PS == GetOwningPlayer()->PlayerState;
        }
        if (Pawn)
        {
            Listed.Add(Pawn);
            Row.Champion = Pawn->GetChampionName().ToString();
            Row.Portrait = Pawn->ChampionResource.Portrait ? Pawn->ChampionResource.Portrait : Pawn->ChampionResource.Portrait_Circle;
            if (!PS)
            {
                Row.SortKey = Pawn->GetName();
                Row.Kills = Pawn->KillCount; Row.Deaths = Pawn->DeathCount;
                Row.Assists = Pawn->AssistCount; Row.CS = Pawn->MinionKillCount;
                Row.bLocal = Pawn == GetOwningPlayerPawn();
            }
        }
    };

    for (APlayerState* State : GS->PlayerArray)
    {
        const auto* PS = Cast<ALOL_PlayerState>(State);
        if (PS && !PS->IsOnlyASpectator()) Add(PS, Cast<ABaseChampion>(PS->GetPawn()));
    }
    // Practice opponents may have no PlayerState.
    for (TActorIterator<ABaseChampion> It(GetWorld()); It; ++It)
    {
        if (!Listed.Contains(*It) && !It->GetPlayerState<ALOL_PlayerState>()) Add(nullptr, *It);
    }
    Next.Sort([](const FRow& A, const FRow& B) { return A.Team != B.Team ? A.Team < B.Team : A.SortKey < B.SortKey; });
    const auto* Match = Cast<ALOL_GameState>(GS);
    const int32 BlueScore = Match ? Match->BlueTeamKills : 0;
    const int32 RedScore = Match ? Match->RedTeamKills : 0;
    if (Next == Rows && BlueScore == BlueKills && RedScore == RedKills) return;
    Rows = MoveTemp(Next);
    BlueKills = BlueScore; RedKills = RedScore;
    List->ClearChildren();
    List->AddChildToVerticalBox(Panel(WidgetTree, Ink, FMargin(8,2,8,9), Label(WidgetTree, TEXT("스코어보드"), 20, Gold, true)));
    DrawTeam(1, BlueKills);
    DrawTeam(2, RedKills);
}

void ULOL_ScoreboardWidget::DrawTeam(uint8 Team, int32 TeamKills)
{
    const bool bBlue = Team == 1;
    auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    const FString TeamTitle = FString::Printf(TEXT("%s   ·   %d킬"), bBlue ? TEXT("블루 팀") : TEXT("레드 팀"), TeamKills);
    Column(WidgetTree, Line, Label(WidgetTree, TeamTitle, 14, bBlue ? Blue : Red, true), NameWidth);
    Column(WidgetTree, Line, Label(WidgetTree, TEXT("K / D / A"), 12, Muted), ScoreWidth, HAlign_Center);
    Column(WidgetTree, Line, Label(WidgetTree, TEXT("CS"), 12, Muted), CSWidth, HAlign_Center);
    Column(WidgetTree, Line, Label(WidgetTree, TEXT("아이템"), 12, Muted), ItemsWidth, HAlign_Center);
    List->AddChildToVerticalBox(Panel(WidgetTree, bBlue ? FLinearColor(.019f,.081f,.12f) : FLinearColor(.12f,.044f,.046f), FMargin(9,6), Line));
    for (const FRow& Row : Rows) if (Row.Team == Team) DrawRow(Row);
}

void ULOL_ScoreboardWidget::DrawRow(const FRow& Row)
{
    auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
    auto* Identity = WidgetTree->ConstructWidget<UHorizontalBox>();
    Identity->AddChildToHorizontalBox(Icon(WidgetTree, Row.Portrait.Get(), 36));
    auto* Names = WidgetTree->ConstructWidget<UVerticalBox>();
    Names->AddChildToVerticalBox(Label(WidgetTree, Row.Champion, 14, Row.bLocal ? Gold : White, true));
    if (!Row.Player.IsEmpty()) Names->AddChildToVerticalBox(Label(WidgetTree, Row.Player, 11, Muted));
    auto* NamesSlot = Identity->AddChildToHorizontalBox(Names);
    NamesSlot->SetPadding(FMargin(9,0,0,0));
    NamesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    NamesSlot->SetVerticalAlignment(VAlign_Center);
    Column(WidgetTree, Line, Identity, NameWidth, HAlign_Fill);
    Column(WidgetTree, Line, Label(WidgetTree, FString::Printf(TEXT("%d / %d / %d"), Row.Kills, Row.Deaths, Row.Assists), 15, White), ScoreWidth, HAlign_Center);
    Column(WidgetTree, Line, Label(WidgetTree, FString::FromInt(Row.CS), 15, White), CSWidth, HAlign_Center);
    auto* Items = WidgetTree->ConstructWidget<UHorizontalBox>();
    auto* PC = GetOwningPlayer<ALOL_PlayerController>();
    for (int32 Index = 0; Index < 6; ++Index)
    {
        const FName Item = Row.Items.IsValidIndex(Index) ? Row.Items[Index] : NAME_None;
        UTexture2D* Texture = !Item.IsNone() && PC ? PC->LoadItemIconTexture(Item) : nullptr;
        Items->AddChildToHorizontalBox(Icon(WidgetTree, Texture, 32, Item.IsNone() ? FString() : Item.ToString()))->SetPadding(FMargin(2,0));
    }
    Column(WidgetTree, Line, Items, ItemsWidth, HAlign_Center);
    List->AddChildToVerticalBox(Panel(WidgetTree, Row.bLocal ? FLinearColor(.064f,.067f,.054f) : Ink, FMargin(9,4), Line));
}

