#pragma once

#include "Blueprint/UserWidget.h"
#include "LOL_ScoreboardWidget.generated.h"

class UVerticalBox;

UCLASS()
class ULOL_ScoreboardWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    struct FRow
    {
        FString Champion, Player, SortKey;
        TWeakObjectPtr<UTexture2D> Portrait;
        TArray<FName> Items;
        int32 Kills = 0, Deaths = 0, Assists = 0, CS = 0;
        uint8 Team = 0;
        bool bLocal = false;
        bool operator==(const FRow&) const = default;
    };

    void Refresh();
    void DrawTeam(uint8 Team, int32 TeamKills);
    void DrawRow(const FRow& Row);
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> List;
    TArray<FRow> Rows;
    int32 BlueKills = INDEX_NONE, RedKills = INDEX_NONE;
    FTimerHandle RefreshTimer;
};
