// 자신이 플레이하고 있는 챔피언을 조작하기 위한 컨트롤러입니다.
// ---------------------------------------------------------------------------
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LOL_PlayerController.generated.h"

class ALOL_PlayerController;

UCLASS()
class LOL_UNREAL_API ULOL_ShopButtonBinding : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(ALOL_PlayerController* InOwnerController, FName InItemName, bool bInBuyButton, bool bInSellButton = false);

	UFUNCTION()
	void HandleClicked();

private:
	UPROPERTY()
	ALOL_PlayerController* OwnerController = nullptr;

	UPROPERTY()
	FName ItemName = NAME_None;

	UPROPERTY()
	bool bBuyButton = false;

	UPROPERTY()
	bool bSellButton = false;
};

UCLASS()
class LOL_UNREAL_API ALOL_PlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALOL_PlayerController();

	class UTexture2D* LoadItemIconTexture(FName ItemName);
	void SetSelectedChampionClass(TSubclassOf<class ABaseChampion> InChampionClass);

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Player Data")
	TSubclassOf<class ABaseChampion> SelectedChampionClass;

	void OnRightClick();
	void OnLeftClick();
	void OnSkillQ();
	void OnSkillW();
	void OnSkillE();
	void OnSkillR();
	void OnSummonerSpell1();
	void OnSummonerSpell2();
	void OnAKey();
	void OnToggleShop();
	void OnRecall();
	UFUNCTION(BlueprintCallable, Category = "UI")
	void OnQuitGame();

	void CancelQuitGame();
	void ConfirmQuitGame();
	bool GetMatchVictory(bool& bOutVictory) const;

	// Sent only to the controller owning the damaged champion, before death handling.
	UFUNCTION(Client, Unreliable)
	void Client_PlayDamageVignette(APawn* Victim, float DamageFraction);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Damage Feedback")
	bool bEnableDamageVignette = true;

	void OnToggleCamera();
	void OnToggleCameraLock();
	void FreeCameraEdgeScroll(float DeltaTime);
	virtual void AcknowledgePossession(APawn* P) override;
	void InitCameraAnchor(APawn* TargetPawn);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class ULOL_CursorWidget> CursorWidgetClass;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class UUserWidget> ShopWidgetClass;

	void UpdateCursorSelection();
	void ChangeCursorType(FString NewStateName);

	UFUNCTION(BlueprintCallable, Category = "Shop")
	void RequestBuyItem(FName ItemName);

	void SelectShopItem(FName ItemName);
	void SelectInventoryItem(int32 ItemSlotIndex);
	void BuySelectedShopItem();
	void SellSelectedShopItem();
	bool IsNearTeamShop() const;

	UFUNCTION(Server, Reliable)
	void Server_BuyItem(FName ItemName);

	UFUNCTION(Server, Reliable)
	void Server_SellItem(int32 ItemSlotIndex);

	UFUNCTION(Client, Reliable)
	void Client_OnItemPurchased(FName ItemName);

	UFUNCTION(Client, Reliable)
	void Client_OnInventoryChanged(const TArray<FName>& ItemNames);

	UFUNCTION(BlueprintCallable, Category = "Minimap")
	void MoveCameraToMinimapUV(const FVector2D& UV);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Bounds")
	FVector2D MinimapWorldMin = FVector2D(-3950.f, -7920.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Bounds")
	FVector2D MinimapWorldMax = FVector2D(8250.f, 4280.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minimap|Bounds")
	bool bInvertMinimapY = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnRep_Pawn() override;

	virtual void FlushPressedKeys() override;
	virtual void SetupInputComponent() override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputMappingContext* DefaultMappingContext;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* RightClickAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* LeftClickAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* SkillQAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* SkillWAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* SkillEAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* SkillRAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* SpaceBarAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* AKeyAction;
	
	UPROPERTY()
	class UNiagaraSystem* ClickFX;
	UPROPERTY()
	class UNiagaraSystem* AClickFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input|Targeting")
	float ExpandedTargetTraceRadius = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input|Targeting")
	float ExpandedTargetTraceDistance = 100000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	class UDataTable* ItemDataTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	float ShopPurchaseRange = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	bool bRequireShopRange = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	TArray<FName> ShopActorTags;
private:
	UPROPERTY(Transient)
	TObjectPtr<class ULOL_DamageVignetteWidget> DamageVignetteWidget;

	void UpdateMatchResult();
	void ContinueFromMatch();
	UFUNCTION(Server, Reliable)
	void Server_ReturnToLobby();
	UFUNCTION(Client, Reliable)
	void Client_KeepResultForLobby(bool bVictory);
	bool bContinuedFromMatch = false;

	UPROPERTY(Transient)
	class ULOL_GameResultWidget* GameResultWidget = nullptr;

	bool IsSkillLevelUpInputDown() const;
	void HandleSkillInput(uint8 SkillKey, FName SkillName);
	bool GetTargetAwareHitUnderCursor(FHitResult& OutHit) const;
	bool IsClickableAttackTarget(AActor* TargetActor) const;
	bool IsExpandedClickableAttackTarget(AActor* TargetActor) const;
	bool IsInShopRange() const;
	bool FindItemData(FName ItemName, struct FItemData& OutItemData) const;
	void PublishInventory();
	void ShowScoreboard();
	void HideScoreboard();
	UPROPERTY(Transient)
	TObjectPtr<class ULOL_ScoreboardWidget> ScoreboardWidget;
	void BindShopWidgetButtons();
	bool DoesButtonLookLikeBuyButton(class UButton* Button) const;
	bool DoesButtonLookLikeSellButton(class UButton* Button) const;
	void CollectShopItemNames(TArray<FName>& OutItemNames) const;

	UPROPERTY()
	class ACamera* CameraAnchor;

	UPROPERTY()
	class ABaseChampion* MyChampion;

	UPROPERTY()
	class ULOL_CursorWidget* MyCursorWidget;

	UPROPERTY()
	class UUserWidget* ShopWidget;

	UPROPERTY(Transient)
	class ULOL_QuitConfirmWidget* QuitConfirmWidget = nullptr;

	bool bMouseCursorBeforeQuitDialog = true;

	UPROPERTY()
	TArray<ULOL_ShopButtonBinding*> ShopButtonBindings;

	UPROPERTY()
	FName SelectedShopItemName = NAME_None;

	UPROPERTY()
	int32 SelectedInventoryItemSlotIndex = INDEX_NONE;

	UPROPERTY()
	TArray<FName> PurchasedItemNames;

	bool bShopButtonsBound = false;
	TMap<FName, TWeakObjectPtr<class UButton>> ShopItemButtons;
	TSharedPtr<class FLOL_ShopInputProcessor> ShopInputProcessor;

	FString LastCursorState;

	// Debug
	friend class ULOL_DebugPanel;
	UPROPERTY(Transient)
	TObjectPtr<class ULOL_DebugPanel> DebugPanel;
	bool bPickingDebugDestination = false;
	void RunDebugPanelAction(int32 Row);
	UFUNCTION()
	void RefreshDebugPanel();
	UFUNCTION(Server, Reliable)
	void Server_SetDebugMode(bool bEnabled);
	void SetAuthorityDebugMode(bool bEnabled);
	UFUNCTION()
	void OnRep_DebugMode();
	UPROPERTY(ReplicatedUsing=OnRep_DebugMode)
	bool bIsDebugModeEnabled = false;

	void ChangeModeDebugMode();
	void DebugRecover();
	void DebugLevelUp();
	void DebugAddGold();
	void DebugTeleport();
	void DebugResetSkillCooldown();
	void DebugReturnToBase();
	void DebugTestVision();
	void DebugResetGame();

	UFUNCTION(Server, Reliable)
	void Server_DebugLevelUp();

	UFUNCTION(Server, Reliable)
	void Server_DebugAddGold();

	UFUNCTION(Server, Reliable)
	void Server_DebugTeleport(const FVector& Location);

	UFUNCTION(Server, Reliable)
	void Server_DebugReturnToBase();

	/*UFUNCTION(Server, Reliable)
	void Server_DebugResetGame();*/

	UPROPERTY(ReplicatedUsing=RefreshDebugPanel)
	bool bIsAutoRecoverActive = false;
	FTimerHandle AutoRecoverTimerHandle;

	UPROPERTY(ReplicatedUsing=RefreshDebugPanel)
	bool bIsAutoResetCooldownActive = false;
	FTimerHandle AutoResetCooldownTimerHandle;

	UFUNCTION(Server, Reliable)
	void Server_ToggleAutoRecover();

	UFUNCTION(Server, Reliable)
	void Server_ToggleAutoResetCooldown();

	void DoAutoRecover();
	void DoAutoResetCooldown();
};
