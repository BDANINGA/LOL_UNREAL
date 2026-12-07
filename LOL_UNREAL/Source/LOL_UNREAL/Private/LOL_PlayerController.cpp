// Fill out your copyright notice in the Description page of Project Settings.
// 자신이 플레이하고 있는 챔피언을 조작하기 위한 컨트롤러입니다.
// 1. 이동
// 2. 공격
// ---------------------------------------------------------------------------

#include "LOL_PlayerController.h"
#include "LOL_HUD.h"
#include "LOL_GameState.h"
#include "Lobby/LOL_GameInstance.h"
#include "LOL_PlayerState.h"
#include "BaseChampion.h"
#include "Minion/BaseMinion.h"
#include "JungleMonster/BaseJungleMonster.h"
#include "Camera.h"
#include "VisionManager/VisionManager.h"

#include "Widget/LOL_CursorWidget.h"
#include "Widget/LOL_HUDWidget.h"
#include "Widget/LOL_QuitConfirmWidget.h"
#include "Widget/LOL_DebugPanel.h"
#include "Components/CapsuleComponent.h"
#include "Widget/LOL_DamageVignetteWidget.h"
#include "Widget/LOL_GameResultWidget.h"
#include "Widget/LOL_ScoreboardWidget.h"
#include "Widget/LOL_ShopInputProcessor.h"

#include "Component/LOL_MoveComponent.h"
#include "Component/LOL_StateComponent.h"
#include "Component/LOL_StatComponent.h"
#include "Component/LOL_UIComponent.h"
#include "Component/LOL_LifeCycleComponent.h"
#include "Component/Champion_SkillComponent.h"
#include "Component/LOL_SummonerSpellComponent.h"
#include "GamePlayTag/LOL_GamePlayTags.h"
#include "Item/LOL_ItemData.h"

#include "Net/UnrealNetwork.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "NiagaraFunctionLibrary.h" 
#include "NiagaraSystem.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ContentWidget.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"

void ULOL_ShopButtonBinding::Initialize(ALOL_PlayerController* InOwnerController, FName InItemName, bool bInBuyButton, bool bInSellButton)
{
	OwnerController = InOwnerController;
	ItemName = InItemName;
	bBuyButton = bInBuyButton;
	bSellButton = bInSellButton;
}

void ULOL_ShopButtonBinding::HandleClicked()
{
	if (!OwnerController)
	{
		return;
	}

	if (bBuyButton)
	{
		OwnerController->BuySelectedShopItem();
		return;
	}

	if (bSellButton)
	{
		OwnerController->SellSelectedShopItem();
		return;
	}

	OwnerController->SelectShopItem(ItemName);
}

ALOL_PlayerController::ALOL_PlayerController()
{
	bAutoManageActiveCameraTarget = false;

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> IMC_Default(TEXT("/Game/Level/input/IMC_Default.IMC_Default"));
	if (IMC_Default.Succeeded()) DefaultMappingContext = IMC_Default.Object;

	static ConstructorHelpers::FObjectFinder<UInputAction> IA_RightClick(TEXT("/Game/Level/input/IA_RightClick.IA_RightClick"));
	if (IA_RightClick.Succeeded()) RightClickAction = IA_RightClick.Object;
	static ConstructorHelpers::FObjectFinder<UInputAction> IA_LeftClick(TEXT("/Game/Level/input/IA_LeftClick.IA_LeftClick"));
	if (IA_LeftClick.Succeeded()) LeftClickAction = IA_LeftClick.Object;

	static ConstructorHelpers::FObjectFinder<UInputAction> IA_SkillQ(TEXT("/Game/Level/input/IA_SkillQ.IA_SkillQ"));
	if (IA_SkillQ.Succeeded()) SkillQAction = IA_SkillQ.Object;
	static ConstructorHelpers::FObjectFinder<UInputAction> IA_SkillW(TEXT("/Game/Level/input/IA_SkillW.IA_SkillW"));
	if (IA_SkillW.Succeeded()) SkillWAction = IA_SkillW.Object;
	static ConstructorHelpers::FObjectFinder<UInputAction> IA_SkillE(TEXT("/Game/Level/input/IA_SkillE.IA_SkillE"));
	if (IA_SkillE.Succeeded()) SkillEAction = IA_SkillE.Object;
	static ConstructorHelpers::FObjectFinder<UInputAction> IA_SkillR(TEXT("/Game/Level/input/IA_SkillR.IA_SkillR"));
	if (IA_SkillR.Succeeded()) SkillRAction = IA_SkillR.Object;

	static ConstructorHelpers::FObjectFinder<UInputAction> IA_SpaceBar(TEXT("/Game/Level/input/IA_SpaceBar.IA_SpaceBar"));
	if (IA_SpaceBar.Succeeded()) SpaceBarAction = IA_SpaceBar.Object;

	static ConstructorHelpers::FObjectFinder<UInputAction> IA_AKey(TEXT("/Game/Level/input/IA_A.IA_A"));
	if (IA_AKey.Succeeded()) AKeyAction = IA_AKey.Object;

	static ConstructorHelpers::FClassFinder<ULOL_CursorWidget> CursorWidgetAsset(TEXT("/Game/UI/Cursor/Wbp_CursorWidget.Wbp_CursorWidget_C"));
	if (CursorWidgetAsset.Succeeded()) CursorWidgetClass = CursorWidgetAsset.Class;

	static ConstructorHelpers::FClassFinder<UUserWidget> ShopWidgetAsset(TEXT("/Game/UI/wbp_shop.wbp_shop_C"));
	if (ShopWidgetAsset.Succeeded()) ShopWidgetClass = ShopWidgetAsset.Class;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FXAsset(TEXT("/Game/UI/Cursor/Indicator/FX_ClickIndicator.FX_ClickIndicator"));
	if (FXAsset.Succeeded()) ClickFX = FXAsset.Object;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FXAsset1(TEXT("/Game/UI/Cursor/Indicator/FX_AttackIndicator.FX_AttackIndicator"));
	if (FXAsset1.Succeeded()) AClickFX = FXAsset1.Object;

	ItemDataTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/LOL_Data/Data_Champions/Data_ItemStats.Data_ItemStats"));
	if (!ItemDataTable)
	{
		ItemDataTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/LOL_Data/Data_Items/Data_ItemStats.Data_ItemStats"));
	}

	ShopActorTags.Add(FName("Shop"));
	ShopActorTags.Add(FName("shop"));
	ShopActorTags.Add(FName("ItemShop"));
}

void ALOL_PlayerController::SetSelectedChampionClass(
	TSubclassOf<ABaseChampion> InChampionClass)
{
	if (HasAuthority())
	{
		SelectedChampionClass = InChampionClass;
	}
}

void ALOL_PlayerController::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALOL_PlayerController, SelectedChampionClass);
	DOREPLIFETIME_CONDITION(ALOL_PlayerController, bIsDebugModeEnabled, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ALOL_PlayerController, bIsAutoRecoverActive, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ALOL_PlayerController, bIsAutoResetCooldownActive, COND_OwnerOnly);
}

void ALOL_PlayerController::MoveCameraToMinimapUV(const FVector2D& UV)
{
	// 1. 현재 카메라의 View Target 확인
	AActor* CameraActor = GetViewTarget();

	// 2. UV 범위 제한
	const float U = FMath::Clamp(UV.X, 0.0f, 1.0f);

	float V = FMath::Clamp(UV.Y, 0.0f, 1.0f);

	if (bInvertMinimapY)
	{
		V = 1.0f - V;
	}

	// 3. 미니맵 좌표를 월드 좌표로 변환
	const float WorldX = FMath::Lerp(
		MinimapWorldMin.X,
		MinimapWorldMax.X,
		U
	);

	const float WorldY = FMath::Lerp(
		MinimapWorldMin.Y,
		MinimapWorldMax.Y,
		V
	);

	// 4. 기존 카메라 높이 유지
	FVector NewLocation = CameraActor->GetActorLocation();

	NewLocation.X = WorldX - 200.0f;
	NewLocation.Y = WorldY + 200.0f;

	// 5. 카메라 즉시 이동
	CameraActor->SetActorLocation(
		NewLocation,
		false,
		nullptr,
		ETeleportType::TeleportPhysics
	);
}

void ALOL_PlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		bShowMouseCursor = true;
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);

		if (CursorWidgetClass)
		{
			MyCursorWidget = CreateWidget<ULOL_CursorWidget>(this, CursorWidgetClass);
			if (MyCursorWidget)
			{
				SetMouseCursorWidget(EMouseCursor::Default, MyCursorWidget);
			}
		}

	}
	
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	CameraAnchor = GetWorld()->SpawnActor<ACamera>(ACamera::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);

	if (CameraAnchor)
	{
		CameraAnchor->SetFollowTarget(GetPawn());
		SetViewTarget(CameraAnchor);
	}
}
void ALOL_PlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	MyChampion = Cast<ABaseChampion>(InPawn);
}

void ALOL_PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DebugPanel) { DebugPanel->RemoveFromParent(); DebugPanel = nullptr; }
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoRecoverTimerHandle);
		World->GetTimerManager().ClearTimer(AutoResetCooldownTimerHandle);
	}

	if (DamageVignetteWidget)
	{
		DamageVignetteWidget->RemoveFromParent();
		DamageVignetteWidget = nullptr;
	}
	if (GameResultWidget)
	{
		GameResultWidget->RemoveFromParent();
		GameResultWidget = nullptr;
	}
	if (ShopInputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ShopInputProcessor);
	}
	ShopInputProcessor.Reset();
	if (QuitConfirmWidget)
	{
		QuitConfirmWidget->RemoveFromParent();
		QuitConfirmWidget = nullptr;
	}
	HideScoreboard();
	Super::EndPlay(EndPlayReason);
}

void ALOL_PlayerController::Client_PlayDamageVignette_Implementation(APawn* Victim, float DamageFraction)
{
	if (!IsLocalController() || !bEnableDamageVignette || !Victim || Victim != GetPawn()
		|| !Cast<ABaseChampion>(Victim) || DamageFraction <= 0.0f) return;
	if (!DamageVignetteWidget)
	{
		DamageVignetteWidget = CreateWidget<ULOL_DamageVignetteWidget>(this, ULOL_DamageVignetteWidget::StaticClass());
		if (!DamageVignetteWidget) return;
		DamageVignetteWidget->AddToPlayerScreen(50);
	}
	DamageVignetteWidget->PlayHit(Victim, DamageFraction);
}

void ALOL_PlayerController::OnRep_Pawn()
{
	Super::OnRep_Pawn();
	MyChampion = Cast<ABaseChampion>(GetPawn());
}
void ALOL_PlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (IsLocalController())
	{
		UpdateMatchResult();
		if (GameResultWidget) return;
		UpdateCursorSelection();
		FreeCameraEdgeScroll(DeltaTime);

		AVisionManager* VisionManager =
			Cast<AVisionManager>(
				UGameplayStatics::GetActorOfClass(
					GetWorld(),
					AVisionManager::StaticClass()
				)
			);

		if (!VisionManager)
			return;
		VisionManager->UpdateFoW();
	}

	FreeCameraEdgeScroll(DeltaTime);
}

bool ALOL_PlayerController::GetMatchVictory(bool& bOutVictory) const
{
	bOutVictory = false;
	const ALOL_GameState* GS = GetWorld()->GetGameState<ALOL_GameState>();
	if (!GS || !GS->HasMatchFinished()) return false;

	const ALOL_PlayerState* PS = GetPlayerState<ALOL_PlayerState>();
	uint8 TeamID = PS ? PS->TeamID : 0;
	if (TeamID != 1 && TeamID != 2)
	{
		// Standalone PIE can have no lobby team assigned yet.
		const ULOL_StateComponent* State = GetPawn() ? GetPawn()->FindComponentByClass<ULOL_StateComponent>() : nullptr;
		const bool bBlue = State && State->HasStatusTag(LOLTags::Team_Blue);
		const bool bRed = State && State->HasStatusTag(LOLTags::Team_Red);
		if (bBlue == bRed) return false;
		TeamID = bBlue ? 1 : 2;
	}
	bOutVictory = GS->GetWinningTeamID() == TeamID;
	return true;
}

void ALOL_PlayerController::UpdateMatchResult()
{
	if (!IsLocalController() || GameResultWidget) return;
	bool bVictory = false;
	// Retry until both replicated result and local team are available, including late joins.
	if (!GetMatchVictory(bVictory)) return;
	GameResultWidget = CreateWidget<ULOL_GameResultWidget>(this, ULOL_GameResultWidget::StaticClass());
	if (GameResultWidget)
	{
		HideScoreboard();
		if (QuitConfirmWidget) CancelQuitGame();
		if (ShopWidget && ShopWidget->IsInViewport()) OnToggleShop();
		GameResultWidget->OnContinue.BindUObject(this, &ThisClass::ContinueFromMatch);
		GameResultWidget->SetVictory(bVictory);
		GameResultWidget->AddToPlayerScreen(5000);
		GameResultWidget->FocusContinue();
	}
}

void ALOL_PlayerController::ContinueFromMatch()
{
	bContinuedFromMatch = true;
	if (ULOL_GameInstance* GI = GetGameInstance<ULOL_GameInstance>())
	{
		GI->PendingLobbyResult.Reset();
	}
	Server_ReturnToLobby();
}

void ALOL_PlayerController::Client_KeepResultForLobby_Implementation(bool bVictory)
{
	if (!bContinuedFromMatch)
	{
		if (ULOL_GameInstance* GI = GetGameInstance<ULOL_GameInstance>())
		{
			GI->PendingLobbyResult = bVictory;
		}
	}
}

void ALOL_PlayerController::Server_ReturnToLobby_Implementation()
{
	UWorld* World = GetWorld();
	const ALOL_GameState* GS = World->GetGameState<ALOL_GameState>();
	if (!GS || !GS->HasMatchFinished() || !World->NextURL.IsEmpty() || World->IsInSeamlessTravel()) return;

	// ServerTravel moves the whole room. Keep the banner for players who haven't clicked yet.
	for (auto It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ALOL_PlayerController* Other = Cast<ALOL_PlayerController>(It->Get());
		bool bVictory = false;
		if (Other && Other != this && Other->GetMatchVictory(bVictory))
		{
			Other->Client_KeepResultForLobby(bVictory);
		}
	}
	World->ServerTravel(TEXT("/Game/Lobby/Lobby?game=/Game/Lobby/MyGM_Lobby.MyGM_Lobby_C?SeamlessTravel"), true);
}

void ALOL_PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInputComponent->BindAction(RightClickAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnRightClick);
		EnhancedInputComponent->BindAction(LeftClickAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnLeftClick);
		EnhancedInputComponent->BindAction(SkillQAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnSkillQ);
		EnhancedInputComponent->BindAction(SkillWAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnSkillW);
		EnhancedInputComponent->BindAction(SkillEAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnSkillE);
		EnhancedInputComponent->BindAction(SkillRAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnSkillR);
		EnhancedInputComponent->BindAction(SpaceBarAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnToggleCamera);
		EnhancedInputComponent->BindAction(SpaceBarAction, ETriggerEvent::Completed, this, &ALOL_PlayerController::OnToggleCamera);
		EnhancedInputComponent->BindAction(AKeyAction, ETriggerEvent::Started, this, &ALOL_PlayerController::OnAKey);
	}

	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ALOL_PlayerController::ShowScoreboard);
	InputComponent->BindKey(EKeys::Tab, IE_Released, this, &ALOL_PlayerController::HideScoreboard);
	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ALOL_PlayerController::OnToggleShop);
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ALOL_PlayerController::OnRecall);
	InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ALOL_PlayerController::OnSummonerSpell1);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ALOL_PlayerController::OnSummonerSpell2);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ALOL_PlayerController::OnQuitGame);
	InputComponent->BindKey(EKeys::Y, IE_Pressed, this, &ALOL_PlayerController::OnToggleCameraLock);

	InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ALOL_PlayerController::ChangeModeDebugMode);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ALOL_PlayerController::DebugRecover);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALOL_PlayerController::DebugLevelUp);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ALOL_PlayerController::DebugAddGold);
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ALOL_PlayerController::DebugTeleport);
	InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ALOL_PlayerController::DebugResetSkillCooldown);
	InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ALOL_PlayerController::DebugReturnToBase);
	InputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ALOL_PlayerController::DebugTestVision);
	InputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &ALOL_PlayerController::DebugResetGame);
}

void ALOL_PlayerController::ShowScoreboard()
{
    if (!IsLocalController() || GameResultWidget || (QuitConfirmWidget && QuitConfirmWidget->IsInViewport())) return;
    if (!ScoreboardWidget)
        ScoreboardWidget = CreateWidget<ULOL_ScoreboardWidget>(this, ULOL_ScoreboardWidget::StaticClass());
    if (ScoreboardWidget && !ScoreboardWidget->IsInViewport()) ScoreboardWidget->AddToPlayerScreen(45);
}

void ALOL_PlayerController::HideScoreboard()
{
    if (ScoreboardWidget && ScoreboardWidget->IsInViewport()) ScoreboardWidget->RemoveFromParent();
}

void ALOL_PlayerController::FlushPressedKeys()
{
    HideScoreboard();
    Super::FlushPressedKeys();
}

void ALOL_PlayerController::OnQuitGame()
{
	if (!IsLocalController())
	{
		return;
	}

	if (QuitConfirmWidget)
	{
		CancelQuitGame();
		return;
	}

	HideScoreboard();
	QuitConfirmWidget = CreateWidget<ULOL_QuitConfirmWidget>(this, ULOL_QuitConfirmWidget::StaticClass());
	if (!QuitConfirmWidget)
	{
		return;
	}
	bMouseCursorBeforeQuitDialog = bShowMouseCursor;
	QuitConfirmWidget->AddToViewport(10000);
	bShowMouseCursor = true;
	ChangeCursorType(TEXT("Normal"));
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(QuitConfirmWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(InputMode);
	QuitConfirmWidget->FocusCancelButton();
}

void ALOL_PlayerController::CancelQuitGame()
{
	if (!QuitConfirmWidget)
	{
		return;
	}
	QuitConfirmWidget->RemoveFromParent();
	QuitConfirmWidget = nullptr;
	bShowMouseCursor = bMouseCursorBeforeQuitDialog;
	FInputModeGameAndUI InputMode;
	if (ShopWidget && ShopWidget->IsInViewport())
	{
		InputMode.SetWidgetToFocus(ShopWidget->TakeWidget());
	}
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

void ALOL_PlayerController::ConfirmQuitGame()
{
	if (IsLocalController() && QuitConfirmWidget)
	{
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

void ALOL_PlayerController::OnRecall()
{
	ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (Champion)
	{
		Champion->StartRecall();
	}
}

void ALOL_PlayerController::OnRightClick()
{
	FHitResult HitResult;
	if (GetTargetAwareHitUnderCursor(HitResult))
	{
		AActor* HitActor = HitResult.GetActor();
		if (MyChampion && MyChampion->IsLocallyControlled())
		{
			MyChampion->SetIsPressA(false);
			MyChampion->MoveComponent->bIsSearchAttack = false;
			MyChampion->UIComponent->HideRangeIndicator();
			MyChampion->ProcessMoveInput(HitResult.Location, HitActor);

			if (!IsClickableAttackTarget(HitActor))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(
					GetWorld(),
					ClickFX,
					HitResult.Location + FVector(0.f, 0.f, 20.f),
					FRotator(-90.f, 0.f, 0.f)
				);
			}
		}
	}
}
void ALOL_PlayerController::OnLeftClick()
{
	if (bIsDebugModeEnabled && bPickingDebugDestination)
	{
		DebugTeleport();
		return;
	}
	if (MyChampion && MyChampion->IsLocallyControlled())
	{
		if (MyChampion->GetIsPressA())
		{
			FHitResult HitResult;
			
			if (GetTargetAwareHitUnderCursor(HitResult))
			{
				AActor* HitActor = HitResult.GetActor();
				MyChampion->ProcessMoveInput(HitResult.Location, HitActor);
				MyChampion->SetIsPressA(false);
				MyChampion->MoveComponent->bIsSearchAttack = true;
				MyChampion->UIComponent->HideRangeIndicator();

				if (!IsClickableAttackTarget(HitActor))
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(
						GetWorld(),
						AClickFX,
						HitResult.Location + FVector(0.f, 0.f, 20.f),
						FRotator(-90.f, 0.f, 0.f)
					);
				}
			}
		}
	}
}
void ALOL_PlayerController::OnToggleCamera()
{
	if (CameraAnchor)
	{
		bool bNewLock = !CameraAnchor->IsLocked();
		CameraAnchor->SetCameraLock(bNewLock);

		if (bNewLock)
		{
			CameraAnchor->SetFollowTarget(GetPawn());
		}
	}
}

void ALOL_PlayerController::OnToggleCameraLock()
{
	if (!CameraAnchor)
	{
		return;
	}
	const bool bNewLock = !CameraAnchor->IsLocked();
	CameraAnchor->SetCameraLock(bNewLock);
	if (bNewLock)
	{
		CameraAnchor->SetFollowTarget(GetPawn());
	}
}

void ALOL_PlayerController::FreeCameraEdgeScroll(float DeltaTime)
{
	if (QuitConfirmWidget) return;
	if (!CameraAnchor || CameraAnchor->IsLocked()) return;

	int32 ViewportSizeX, ViewportSizeY;
	GetViewportSize(ViewportSizeX, ViewportSizeY);

	float MouseX, MouseY;
	if (GetMousePosition(MouseX, MouseY))
	{
		FVector MoveDir = FVector::ZeroVector;
		float EdgeThreshold = 2.0f; // 가장자리 인식 범위

		// 8방향 체크 로직
		if (MouseX <= EdgeThreshold) MoveDir.X = -1; // 왼쪽
		else if (MouseX >= ViewportSizeX - EdgeThreshold) MoveDir.X = 1; // 오른쪽

		if (MouseY <= EdgeThreshold) MoveDir.Y = -1;
		else if (MouseY >= ViewportSizeY - EdgeThreshold) MoveDir.Y = 1; // 아래

		if (!MoveDir.IsZero())
		{
			MoveDir.Normalize();
			CameraAnchor->MoveAnchor(MoveDir, DeltaTime);
		}
	}
}
void ALOL_PlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);

	if (IsLocalPlayerController())
	{
		InitCameraAnchor(P);
	}
}
void ALOL_PlayerController::InitCameraAnchor(APawn* TargetPawn)
{
	if (!TargetPawn) return;

	if (CameraAnchor)
	{
		CameraAnchor->Destroy();
		CameraAnchor = nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	FVector ChampionLocation = TargetPawn->GetActorLocation();
	CameraAnchor = GetWorld()->SpawnActor<ACamera>(ACamera::StaticClass(), 
		ChampionLocation,
		FRotator::ZeroRotator,
		SpawnParams);

	if (CameraAnchor)
	{
		CameraAnchor->SetFollowTarget(TargetPawn);
		SetViewTarget(CameraAnchor);
	}
}

void ALOL_PlayerController::OnSkillQ()
{
	HandleSkillInput('q', TEXT("Q"));
}
void ALOL_PlayerController::OnSkillW()
{
	HandleSkillInput('w', TEXT("W"));
}
void ALOL_PlayerController::OnSkillE()
{
	HandleSkillInput('e', TEXT("E"));
}
void ALOL_PlayerController::OnSkillR()
{
	HandleSkillInput('r', TEXT("R"));
}

void ALOL_PlayerController::OnSummonerSpell1()
{
	ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (!Champion || !Champion->SummonerSpellComponent)
	{
		return;
	}

	FHitResult HitResult;
	if (!GetTargetAwareHitUnderCursor(HitResult))
	{
		return;
	}

	ABaseChampion* TargetChampion = Cast<ABaseChampion>(HitResult.GetActor());
	if (!TargetChampion || !Champion->IsEnemyActor(TargetChampion))
	{
		return;
	}

	Champion->SummonerSpellComponent->CastExhaust(TargetChampion);
}

void ALOL_PlayerController::OnSummonerSpell2()
{
	ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (!Champion || !Champion->SummonerSpellComponent)
	{
		return;
	}

	FHitResult HitResult;
	if (GetHitResultUnderCursor(ECC_Visibility, false, HitResult))
	{
		Champion->SummonerSpellComponent->CastFlash(HitResult.ImpactPoint);
	}
}

bool ALOL_PlayerController::IsSkillLevelUpInputDown() const
{
	return IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
}

void ALOL_PlayerController::HandleSkillInput(uint8 SkillKey, FName SkillName)
{
	if (!MyChampion)
	{
		return;
	}

	if (IsSkillLevelUpInputDown())
	{
		if (MyChampion->SkillComponent)
		{
			MyChampion->SkillComponent->Server_LevelUpSkill(SkillName);
		}
		return;
	}

	MyChampion->PressSkill(SkillKey);
	MyChampion->SetIsPressA(false);
	if (MyChampion->UIComponent)
	{
		MyChampion->UIComponent->HideRangeIndicator();
	}
}
void ALOL_PlayerController::OnAKey()
{
	if (MyChampion)
	{
		MyChampion->SetIsPressA(true);
		MyChampion->UIComponent->ShowRangeIndicator();
	}
}

void ALOL_PlayerController::OnToggleShop()
{
	if (!IsLocalController())
	{
		return;
	}

	if (!ShopWidget && ShopWidgetClass)
	{
		ShopWidget = CreateWidget<UUserWidget>(this, ShopWidgetClass);
		bShopButtonsBound = false;
	}

	if (!ShopWidget)
	{
		return;
	}

	if (ShopWidget->IsInViewport())
	{
		if (ShopInputProcessor.IsValid())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(ShopInputProcessor);
			ShopInputProcessor->ResetInputState();
		}
		SelectedShopItemName = NAME_None;
		SelectedInventoryItemSlotIndex = INDEX_NONE;
		ShopWidget->RemoveFromParent();
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		return;
	}

	BindShopWidgetButtons();
	SelectedShopItemName = NAME_None;
	SelectedInventoryItemSlotIndex = INDEX_NONE;
	ShopWidget->AddToViewport();
	if (ShopInputProcessor.IsValid())
	{
		ShopInputProcessor->ResetInventorySlots();
		if (ALOL_HUD* LOLHUD = Cast<ALOL_HUD>(GetHUD()))
		{
			if (LOLHUD->MainHUDWidget && LOLHUD->MainHUDWidget->WidgetTree)
			{
				for (int32 SlotIndex = 0; SlotIndex < 6; ++SlotIndex)
				{
					const FName SlotName(*FString::Printf(TEXT("ItemSlot_%d"), SlotIndex + 1));
					ShopInputProcessor->AddInventorySlot(
						LOLHUD->MainHUDWidget->WidgetTree->FindWidget(SlotName), SlotIndex);
				}
			}
		}
		FSlateApplication::Get().RegisterInputPreProcessor(ShopInputProcessor);
	}
	bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(ShopWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

void ALOL_PlayerController::SelectShopItem(FName ItemName)
{
	if (ItemName.IsNone())
	{
		return;
	}

	SelectedShopItemName = ItemName;
}

void ALOL_PlayerController::SelectInventoryItem(int32 ItemSlotIndex)
{
	if (!ShopWidget || !ShopWidget->IsInViewport())
	{
		return;
	}

	if (!PurchasedItemNames.IsValidIndex(ItemSlotIndex))
	{
		SelectedInventoryItemSlotIndex = INDEX_NONE;
		return;
	}

	SelectedInventoryItemSlotIndex = ItemSlotIndex;
}

void ALOL_PlayerController::BuySelectedShopItem()
{
	if (SelectedShopItemName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("Buy item failed. No shop item selected."));
		return;
	}

	const FName ItemToBuy = SelectedShopItemName;
	SelectedShopItemName = NAME_None;
	RequestBuyItem(ItemToBuy);
}

void ALOL_PlayerController::SellSelectedShopItem()
{
	if (!PurchasedItemNames.IsValidIndex(SelectedInventoryItemSlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sell item failed. No inventory item selected."));
		return;
	}

	const int32 ItemSlotIndexToSell = SelectedInventoryItemSlotIndex;
	SelectedInventoryItemSlotIndex = INDEX_NONE;
	Server_SellItem(ItemSlotIndexToSell);
}

void ALOL_PlayerController::RequestBuyItem(FName ItemName)
{
	if (ItemName.IsNone())
	{
		return;
	}

	Server_BuyItem(ItemName);
}

void ALOL_PlayerController::Server_BuyItem_Implementation(FName ItemName)
{
	ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (!Champion || !Champion->StatComponent)
	{
		return;
	}

	if (!IsInShopRange())
	{
		UE_LOG(LogTemp, Warning, TEXT("Buy item failed. Champion is not in shop range. Item=%s"), *ItemName.ToString());
		return;
	}

	FItemData ItemData;
	if (!FindItemData(ItemName, ItemData))
	{
		UE_LOG(LogTemp, Warning, TEXT("Buy item failed. Item row not found. Item=%s"), *ItemName.ToString());
		return;
	}

	struct FConsumedRecipeItem
	{
		int32 InventoryIndex = INDEX_NONE;
		FItemData ItemData;
	};

	TArray<FConsumedRecipeItem> ConsumedRecipeItems;
	TSet<int32> UsedInventoryIndices;
	TSet<FName> ActiveRecipePath;
	int32 ConsumedRecipeValue = 0;

	TFunction<void(FName)> CollectOwnedRecipeItems;
	CollectOwnedRecipeItems =
		[&](FName RecipeItemName)
	{
		for (int32 InventoryIndex = 0;
			InventoryIndex < PurchasedItemNames.Num();
			++InventoryIndex)
		{
			if (UsedInventoryIndices.Contains(InventoryIndex) ||
				PurchasedItemNames[InventoryIndex] != RecipeItemName)
			{
				continue;
			}

			FItemData RecipeItemData;
			if (!FindItemData(RecipeItemName, RecipeItemData))
			{
				return;
			}

			UsedInventoryIndices.Add(InventoryIndex);
			ConsumedRecipeValue += RecipeItemData.Price;
			ConsumedRecipeItems.Add(
				{ InventoryIndex, RecipeItemData });
			return;
		}

		if (ActiveRecipePath.Contains(RecipeItemName))
		{
			return;
		}

		FItemData RecipeItemData;
		if (!FindItemData(RecipeItemName, RecipeItemData))
		{
			return;
		}

		ActiveRecipePath.Add(RecipeItemName);
		for (const FName& ChildRecipeItemName :
			RecipeItemData.RecipeItems)
		{
			CollectOwnedRecipeItems(ChildRecipeItemName);
		}
		ActiveRecipePath.Remove(RecipeItemName);
	};

	for (const FName& RecipeItemName : ItemData.RecipeItems)
	{
		CollectOwnedRecipeItems(RecipeItemName);
	}

	constexpr int32 MaxPurchasableItemSlots = 6;
	const int32 InventoryCountAfterPurchase =
		PurchasedItemNames.Num() - ConsumedRecipeItems.Num() + 1;
	if (InventoryCountAfterPurchase > MaxPurchasableItemSlots)
	{
		UE_LOG(LogTemp, Warning, TEXT("Buy item failed. Inventory is full. Item=%s"), *ItemName.ToString());
		return;
	}

	const int32 PurchasePrice =
		FMath::Max(0, ItemData.Price - ConsumedRecipeValue);
	if (!Champion->StatComponent->SpendGold(
		static_cast<float>(PurchasePrice)))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Buy item failed. Not enough gold. Item=%s Price=%d Gold=%.0f"),
			*ItemName.ToString(),
			PurchasePrice,
			Champion->StatComponent->GetCurrentGold()
		);
		return;
	}

	const FChampionStat BeforeStat = Champion->StatComponent->GetStat();
	ConsumedRecipeItems.Sort(
		[](const FConsumedRecipeItem& Left,
			const FConsumedRecipeItem& Right)
		{
			return Left.InventoryIndex > Right.InventoryIndex;
		});

	for (const FConsumedRecipeItem& ConsumedItem :
		ConsumedRecipeItems)
	{
		Champion->StatComponent->RemoveItemData(
			ConsumedItem.ItemData);
		PurchasedItemNames.RemoveAt(
			ConsumedItem.InventoryIndex);
	}

	Champion->StatComponent->ApplyItemData(ItemData);
	const FChampionStat AfterStat = Champion->StatComponent->GetStat();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Buy item succeeded. Item=%s Price=%d HP %.0f->%.0f MP %.0f->%.0f AD %.1f->%.1f AP %.1f->%.1f AS %.3f->%.3f Armor %.1f->%.1f MR %.1f->%.1f MS %.1f->%.1f"),
		*ItemName.ToString(),
		PurchasePrice,
		BeforeStat.MaxHP,
		AfterStat.MaxHP,
		BeforeStat.MaxMP,
		AfterStat.MaxMP,
		BeforeStat.AttackDamage,
		AfterStat.AttackDamage,
		BeforeStat.AbilityPower,
		AfterStat.AbilityPower,
		BeforeStat.AttackSpeed,
		AfterStat.AttackSpeed,
		BeforeStat.Armor,
		AfterStat.Armor,
		BeforeStat.SpellBlock,
		AfterStat.SpellBlock,
		BeforeStat.MoveSpeed,
		AfterStat.MoveSpeed
	);

	const FName PurchasedItemName = ItemData.Name.IsNone() ? ItemName : ItemData.Name;
	PurchasedItemNames.Add(PurchasedItemName);
	PublishInventory();
}

void ALOL_PlayerController::Server_SellItem_Implementation(int32 ItemSlotIndex)
{
	ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (!Champion || !Champion->StatComponent)
	{
		return;
	}

	if (!PurchasedItemNames.IsValidIndex(ItemSlotIndex))
	{
		return;
	}

	const FName ItemName = PurchasedItemNames[ItemSlotIndex];

	if (!IsInShopRange())
	{
		UE_LOG(LogTemp, Warning, TEXT("Sell item failed. Champion is not in shop range. Item=%s"), *ItemName.ToString());
		return;
	}

	FItemData ItemData;
	if (!FindItemData(ItemName, ItemData))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sell item failed. Item row not found. Item=%s"), *ItemName.ToString());
		return;
	}

	const FName SoldItemName = ItemData.Name.IsNone() ? ItemName : ItemData.Name;

	const FChampionStat BeforeStat = Champion->StatComponent->GetStat();
	Champion->StatComponent->RemoveItemData(ItemData);
	Champion->StatComponent->AddGold(
		static_cast<float>(ItemData.Price));
	PurchasedItemNames.RemoveAt(ItemSlotIndex);
	const FChampionStat AfterStat = Champion->StatComponent->GetStat();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Sell item succeeded. Item=%s Refund=%d HP %.0f->%.0f MP %.0f->%.0f AD %.1f->%.1f AP %.1f->%.1f AS %.3f->%.3f Armor %.1f->%.1f MR %.1f->%.1f MS %.1f->%.1f"),
		*SoldItemName.ToString(),
		ItemData.Price,
		BeforeStat.MaxHP,
		AfterStat.MaxHP,
		BeforeStat.MaxMP,
		AfterStat.MaxMP,
		BeforeStat.AttackDamage,
		AfterStat.AttackDamage,
		BeforeStat.AbilityPower,
		AfterStat.AbilityPower,
		BeforeStat.AttackSpeed,
		AfterStat.AttackSpeed,
		BeforeStat.Armor,
		AfterStat.Armor,
		BeforeStat.SpellBlock,
		AfterStat.SpellBlock,
		BeforeStat.MoveSpeed,
		AfterStat.MoveSpeed
	);

	PublishInventory();
}

void ALOL_PlayerController::UpdateCursorSelection()
{
	if (QuitConfirmWidget) return;
	if (!IsLocalController() || !MyCursorWidget) return;
	if (!MyChampion) return;

	FHitResult Hit;
	if (GetTargetAwareHitUnderCursor(Hit))
	{
		AActor* TargetActor = Hit.GetActor();
		bool bIsEnemyTarget = false;
		if (TargetActor && TargetActor != MyChampion && TargetActor->FindComponentByClass<ULOL_StateComponent>())
		{
			bIsEnemyTarget = IsClickableAttackTarget(TargetActor);
		}
		if (bIsEnemyTarget && MyChampion->GetIsPressA())
		{
			ChangeCursorType(TEXT("SelectEnemy"));
			return;
		}
		else if (bIsEnemyTarget)
		{
			ChangeCursorType(TEXT("Attack")); 
			return;
		}
		else if (MyChampion->GetIsPressA())
		{
			ChangeCursorType(TEXT("Select")); 
			return;
		}
	}

	ChangeCursorType(TEXT("Normal")); 
}

bool ALOL_PlayerController::GetTargetAwareHitUnderCursor(FHitResult& OutHit) const
{
	FHitResult VisibilityHit;
    FCollisionQueryParams VisibleQuery(SCENE_QUERY_STAT(VisibleCursorTrace), false);
    for (const auto& HiddenActor : HiddenActors) VisibleQuery.AddIgnoredActor(HiddenActor.Get());
    FVector2D MousePosition;
    const bool bHasVisibilityHit = GetMousePosition(MousePosition.X, MousePosition.Y) &&
        GetHitResultAtScreenPosition(MousePosition, ECC_Visibility, VisibleQuery, VisibilityHit);

	if (bHasVisibilityHit)
	{
		OutHit = VisibilityHit;
		if (IsClickableAttackTarget(VisibilityHit.GetActor()))
		{
			return true;
		}
	}

	if (!MyChampion)
	{
		return bHasVisibilityHit;
	}

	FVector WorldOrigin;
	FVector WorldDirection;
	if (!DeprojectMousePositionToWorld(WorldOrigin, WorldDirection))
	{
		return bHasVisibilityHit;
	}

	TArray<FHitResult> Hits;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CursorExpandedTargetTrace), false);
	QueryParams.AddIgnoredActor(MyChampion);
    for (const auto& HiddenActor : HiddenActors) QueryParams.AddIgnoredActor(HiddenActor.Get());

	const FVector TraceEnd =
		WorldOrigin + WorldDirection.GetSafeNormal() * ExpandedTargetTraceDistance;

	const bool bHit = GetWorld()->SweepMultiByChannel(
		Hits,
		WorldOrigin,
		TraceEnd,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(ExpandedTargetTraceRadius),
		QueryParams
	);

	if (!bHit)
	{
		return bHasVisibilityHit;
	}

	Hits.Sort([](const FHitResult& A, const FHitResult& B)
	{
		return A.Distance < B.Distance;
	});

	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!IsExpandedClickableAttackTarget(HitActor))
		{
			continue;
		}

		OutHit = Hit;
		OutHit.Location = HitActor->GetActorLocation();
		OutHit.ImpactPoint = HitActor->GetActorLocation();
		return true;
	}

	return bHasVisibilityHit;
}

bool ALOL_PlayerController::IsClickableAttackTarget(AActor* TargetActor) const
{
    if (const auto* Manager = Cast<AVisionManager>(UGameplayStatics::GetActorOfClass(GetWorld(), AVisionManager::StaticClass())))
    {
        if (!Manager->CanTeamSeeActor(MyChampion, TargetActor)) return false;
    }

	return
		MyChampion &&
		TargetActor &&
		TargetActor != MyChampion &&
		TargetActor->FindComponentByClass<ULOL_StateComponent>() &&
		MyChampion->IsEnemyActor(TargetActor);
}

bool ALOL_PlayerController::IsExpandedClickableAttackTarget(AActor* TargetActor) const
{
	if (!IsClickableAttackTarget(TargetActor))
	{
		return false;
	}

	return Cast<ABaseMinion>(TargetActor) || Cast<ABaseJungleMonster>(TargetActor);
}

bool ALOL_PlayerController::IsInShopRange() const
{
	if (!bRequireShopRange || ShopPurchaseRange <= 0.f)
	{
		return true;
	}

	return IsNearTeamShop();
}

bool ALOL_PlayerController::IsNearTeamShop() const
{
	if (ShopPurchaseRange <= 0.f)
	{
		return false;
	}

	const ABaseChampion* Champion = MyChampion ? MyChampion : Cast<ABaseChampion>(GetPawn());
	if (!Champion)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector ChampionLocation = Champion->GetActorLocation();
	const bool bChampionIsBlueTeam =
		Champion->StateComponent &&
		Champion->StateComponent->HasStatusTag(LOLTags::Team_Blue);
	const bool bChampionIsRedTeam =
		Champion->StateComponent &&
		Champion->StateComponent->HasStatusTag(LOLTags::Team_Red);

	for (const FName& Tag : ShopActorTags)
	{
		if (Tag.IsNone())
		{
			continue;
		}

		TArray<AActor*> ShopActors;
		UGameplayStatics::GetAllActorsWithTag(World, Tag, ShopActors);

		for (AActor* ShopActor : ShopActors)
		{
			if (!ShopActor)
			{
				continue;
			}

			if (bChampionIsBlueTeam && !ShopActor->ActorHasTag(FName("BlueTeam")))
			{
				continue;
			}
			if (bChampionIsRedTeam && !ShopActor->ActorHasTag(FName("RedTeam")))
			{
				continue;
			}

			if (FVector::Dist2D(ChampionLocation, ShopActor->GetActorLocation()) <= ShopPurchaseRange)
			{
				return true;
			}
		}
	}

	return false;
}

bool ALOL_PlayerController::FindItemData(FName ItemName, FItemData& OutItemData) const
{
	if (!ItemDataTable || ItemName.IsNone())
	{
		return false;
	}

	if (FItemData* FoundRow = ItemDataTable->FindRow<FItemData>(ItemName, TEXT("BuyItem")))
	{
		OutItemData = *FoundRow;
		return true;
	}

	TArray<FItemData*> Rows;
	ItemDataTable->GetAllRows<FItemData>(TEXT("BuyItemFallback"), Rows);
	for (const FItemData* Row : Rows)
	{
		if (!Row)
		{
			continue;
		}

		if (Row->Name == ItemName || FName(*Row->DisplayName) == ItemName)
		{
			OutItemData = *Row;
			return true;
		}
	}

	return false;
}

UTexture2D* ALOL_PlayerController::LoadItemIconTexture(FName ItemName)
{
	// Inventory can be refreshed before the player first opens the shop.
	// Initialize its bindings without adding the widget to the viewport.
	if (!ShopWidget && ShopWidgetClass)
	{
		ShopWidget = CreateWidget<UUserWidget>(this, ShopWidgetClass);
	}
	BindShopWidgetButtons();

	const TWeakObjectPtr<UButton>* ItemButton = ShopItemButtons.Find(ItemName);
	if (!ItemButton || !ItemButton->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Shop item button not found for inventory icon. Item=%s"), *ItemName.ToString());
		return nullptr;
	}

	// Use the exact artwork displayed by the button bound to this purchase.
	UTexture2D* IconTexture = Cast<UTexture2D>(ItemButton->Get()->GetStyle().Normal.GetResourceObject());
	if (!IconTexture)
	{
		UE_LOG(LogTemp, Warning, TEXT("Shop item button has no inventory texture. Item=%s"), *ItemName.ToString());
	}

	return IconTexture;
}

void ALOL_PlayerController::Client_OnItemPurchased_Implementation(FName ItemName)
{
	UTexture2D* IconTexture = LoadItemIconTexture(ItemName);
	if (!IconTexture)
	{
		return;
	}

	if (ALOL_HUD* LOLHUD = Cast<ALOL_HUD>(GetHUD()))
	{
		LOLHUD->AddItemIcon(IconTexture);
		UE_LOG(LogTemp, Log, TEXT("Shop item icon added to HUD. Item=%s"), *ItemName.ToString());
	}
}

void ALOL_PlayerController::PublishInventory()
{
    if (ALOL_PlayerState* PS = GetPlayerState<ALOL_PlayerState>())
    {
        PS->ScoreboardItems = PurchasedItemNames;
        PS->ForceNetUpdate();
    }
    Client_OnInventoryChanged(PurchasedItemNames);
}

void ALOL_PlayerController::Client_OnInventoryChanged_Implementation(const TArray<FName>& ItemNames)
{
	PurchasedItemNames = ItemNames;
	SelectedShopItemName = NAME_None;
	SelectedInventoryItemSlotIndex = INDEX_NONE;

	TArray<UTexture2D*> IconTextures;
	for (const FName& ItemName : ItemNames)
	{
		if (UTexture2D* IconTexture = LoadItemIconTexture(ItemName))
		{
			IconTextures.Add(IconTexture);
		}
	}

	if (ALOL_HUD* LOLHUD = Cast<ALOL_HUD>(GetHUD()))
	{
		LOLHUD->SetItemIcons(IconTextures);
		UE_LOG(LogTemp, Log, TEXT("Shop inventory icons refreshed. ItemCount=%d"), ItemNames.Num());
	}
}

void ALOL_PlayerController::BindShopWidgetButtons()
{
	if (bShopButtonsBound || !ShopWidget || !ShopWidget->WidgetTree)
	{
		return;
	}

	TArray<FName> ItemNames;
	CollectShopItemNames(ItemNames);
	if (ItemNames.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Shop button binding failed. No item rows found in ItemDataTable."));
		return;
	}

	TArray<UButton*> Buttons;
	ShopWidget->WidgetTree->ForEachWidget([&Buttons](UWidget* Widget)
	{
		if (UButton* Button = Cast<UButton>(Widget))
		{
			Buttons.Add(Button);
		}
	});

	if (Buttons.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Shop button binding failed. No buttons found in shop widget."));
		return;
	}

	UButton* BuyButton = nullptr;
	UButton* SellButton = nullptr;
	for (UButton* Button : Buttons)
	{
		if (DoesButtonLookLikeBuyButton(Button))
		{
			BuyButton = Button;
			continue;
		}

		if (DoesButtonLookLikeSellButton(Button))
		{
			SellButton = Button;
		}
	}

	if (!SellButton && Buttons.Num() > ItemNames.Num() + 1)
	{
		SellButton = Buttons.Last();
	}

	if (!BuyButton && Buttons.Num() > ItemNames.Num())
	{
		for (int32 ButtonIndex = Buttons.Num() - 1; ButtonIndex >= 0; --ButtonIndex)
		{
			if (Buttons[ButtonIndex] != SellButton)
			{
				BuyButton = Buttons[ButtonIndex];
				break;
			}
		}
	}

	ShopInputProcessor = MakeShared<FLOL_ShopInputProcessor>(this, ShopWidget);
	ShopItemButtons.Reset();
	int32 ItemIndex = 0;
	for (UButton* Button : Buttons)
	{
		if (!Button || Button == BuyButton || Button == SellButton)
		{
			continue;
		}

		if (!ItemNames.IsValidIndex(ItemIndex))
		{
			break;
		}

		ULOL_ShopButtonBinding* Binding = NewObject<ULOL_ShopButtonBinding>(this);
		Binding->Initialize(this, ItemNames[ItemIndex], false);
		ShopItemButtons.Add(ItemNames[ItemIndex], Button);
		ShopInputProcessor->AddItemButton(Button, ItemNames[ItemIndex]);
		Button->OnClicked.AddDynamic(Binding, &ULOL_ShopButtonBinding::HandleClicked);
		ShopButtonBindings.Add(Binding);
		++ItemIndex;
	}

	if (BuyButton)
	{
		ULOL_ShopButtonBinding* BuyBinding = NewObject<ULOL_ShopButtonBinding>(this);
		BuyBinding->Initialize(this, NAME_None, true, false);
		BuyButton->OnClicked.AddDynamic(BuyBinding, &ULOL_ShopButtonBinding::HandleClicked);
		ShopButtonBindings.Add(BuyBinding);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Shop buy button was not found. Add a button with text containing '구매' or make it the last button."));
	}

	if (SellButton)
	{
		ULOL_ShopButtonBinding* SellBinding = NewObject<ULOL_ShopButtonBinding>(this);
		SellBinding->Initialize(this, NAME_None, false, true);
		SellButton->OnClicked.AddDynamic(SellBinding, &ULOL_ShopButtonBinding::HandleClicked);
		ShopButtonBindings.Add(SellBinding);
	}

	bShopButtonsBound = true;
	UE_LOG(
		LogTemp,
		Log,
		TEXT("Shop buttons bound. ItemButtons=%d BuyButton=%s SellButton=%s"),
		ItemIndex,
		BuyButton ? *BuyButton->GetName() : TEXT("None"),
		SellButton ? *SellButton->GetName() : TEXT("None")
	);
}

bool ALOL_PlayerController::DoesButtonLookLikeBuyButton(UButton* Button) const
{
	if (!Button)
	{
		return false;
	}

	if (Button->GetName().Contains(TEXT("Buy")) ||
		Button->GetName().Contains(TEXT("buy")) ||
		Button->GetName().Contains(TEXT("Purchase")) ||
		Button->GetName().Contains(TEXT("purchase")))
	{
		return true;
	}

	UWidget* Content = Button->GetContent();
	if (UTextBlock* TextBlock = Cast<UTextBlock>(Content))
	{
		const FString Text = TextBlock->GetText().ToString();
		return Text.Contains(TEXT("구매")) ||
			Text.Contains(TEXT("Buy")) ||
			Text.Contains(TEXT("buy")) ||
			Text.Contains(TEXT("Purchase")) ||
			Text.Contains(TEXT("purchase"));
	}

	return false;
}

bool ALOL_PlayerController::DoesButtonLookLikeSellButton(UButton* Button) const
{
	if (!Button)
	{
		return false;
	}

	if (Button->GetName().Contains(TEXT("Sell")) ||
		Button->GetName().Contains(TEXT("sell")) ||
		Button->GetName().Contains(TEXT("Sale")) ||
		Button->GetName().Contains(TEXT("sale")))
	{
		return true;
	}

	UWidget* Content = Button->GetContent();
	if (UTextBlock* TextBlock = Cast<UTextBlock>(Content))
	{
		const FString Text = TextBlock->GetText().ToString();
		return Text.Contains(TEXT("판매")) ||
			Text.Contains(TEXT("Sell")) ||
			Text.Contains(TEXT("sell")) ||
			Text.Contains(TEXT("Sale")) ||
			Text.Contains(TEXT("sale"));
	}

	return false;
}

void ALOL_PlayerController::CollectShopItemNames(TArray<FName>& OutItemNames) const
{
	OutItemNames.Reset();

	if (!ItemDataTable)
	{
		return;
	}

	TArray<FItemData*> Rows;
	ItemDataTable->GetAllRows<FItemData>(TEXT("ShopButtonBinding"), Rows);
	for (const FItemData* Row : Rows)
	{
		if (!Row)
		{
			continue;
		}

		OutItemNames.Add(Row->Name.IsNone() ? FName(*Row->DisplayName) : Row->Name);
	}
}

void ALOL_PlayerController::ChangeCursorType(FString NewStateName)
{
	if (MyCursorWidget && LastCursorState != NewStateName)
	{
		MyCursorWidget->SwitchCursorState(NewStateName);
		LastCursorState = NewStateName;
	}
}


void ALOL_PlayerController::ChangeModeDebugMode()
{
	if (!IsLocalController() || QuitConfirmWidget || GameResultWidget) return;
	if (HasAuthority()) SetAuthorityDebugMode(!bIsDebugModeEnabled);
	else Server_SetDebugMode(!bIsDebugModeEnabled);
}

void ALOL_PlayerController::Server_SetDebugMode_Implementation(bool bEnabled)
{
	SetAuthorityDebugMode(bEnabled);
}

void ALOL_PlayerController::SetAuthorityDebugMode(bool bEnabled)
{
	bIsDebugModeEnabled = bEnabled;
	if (!bEnabled)
	{
		bIsAutoRecoverActive = bIsAutoResetCooldownActive = false;
		GetWorldTimerManager().ClearTimer(AutoRecoverTimerHandle);
		GetWorldTimerManager().ClearTimer(AutoResetCooldownTimerHandle);
	}
	OnRep_DebugMode();
	ForceNetUpdate();
}

void ALOL_PlayerController::OnRep_DebugMode()
{
	if (!IsLocalController()) return;
	bPickingDebugDestination = false;
	if (bIsDebugModeEnabled && !DebugPanel)
	{
		DebugPanel = CreateWidget<ULOL_DebugPanel>(this, ULOL_DebugPanel::StaticClass());
		if (DebugPanel) DebugPanel->AddToPlayerScreen(150);
	}
	else if (!bIsDebugModeEnabled && DebugPanel)
	{
		DebugPanel->RemoveFromParent();
		DebugPanel = nullptr;
	}
	RefreshDebugPanel();
}

void ALOL_PlayerController::RefreshDebugPanel()
{
	if (DebugPanel) DebugPanel->Refresh();
}

void ALOL_PlayerController::RunDebugPanelAction(int32 Row)
{
	if (!bIsDebugModeEnabled || !IsLocalController()) return;
	if (Row != 4) bPickingDebugDestination = false;
	switch (Row)
	{
	case 1: DebugRecover(); break;
	case 2: DebugLevelUp(); break;
	case 3: DebugAddGold(); break;
	case 4: bPickingDebugDestination = !bPickingDebugDestination; break;
	case 5: DebugResetSkillCooldown(); break;
	case 6: DebugReturnToBase(); break;
	}
	RefreshDebugPanel();
}

void ALOL_PlayerController::DebugRecover()
{
	if (!bIsDebugModeEnabled) return;
	if (!MyChampion)
	{
		return;
	}

	// 멀티플레이어 환경 권한 체크
	if (!HasAuthority())
	{
		Server_ToggleAutoRecover();
		return;
	}

	// 스위치 토글 (ON <-> OFF)
	bIsAutoRecoverActive = !bIsAutoRecoverActive;
	RefreshDebugPanel();
	ForceNetUpdate();
	UWorld* World = GetWorld();
	if (!World) return;

	if (bIsAutoRecoverActive)
	{
		// 켜지는 순간 즉시 한 번 회복 후 1초마다 반복 설정 (Looping = true)
		if (MyChampion->StatComponent)
		{
			MyChampion->StatComponent->SetHP(MyChampion->StatComponent->GetStat().MaxHP);
			MyChampion->StatComponent->SetMP(MyChampion->StatComponent->GetStat().MaxMP);
		}
		World->GetTimerManager().SetTimer(AutoRecoverTimerHandle, this, &ALOL_PlayerController::DoAutoRecover, 1.0f, true);
		UE_LOG(LogTemp, Log, TEXT("[DEBUG] Auto Recover ON (1초마다 체력/마나 회복)"));
	}
	else
	{
		// 꺼질 때 타이머 해제
		World->GetTimerManager().ClearTimer(AutoRecoverTimerHandle);
		UE_LOG(LogTemp, Log, TEXT("[DEBUG] Auto Recover OFF"));
	}
}
void ALOL_PlayerController::Server_ToggleAutoRecover_Implementation()
{
	if (!bIsDebugModeEnabled) return;
	DebugRecover();
}

void ALOL_PlayerController::DoAutoRecover()
{
	if (!MyChampion || !MyChampion->StatComponent)
	{
		return;
	}

	MyChampion->StatComponent->SetHP(MyChampion->StatComponent->GetStat().MaxHP);
	MyChampion->StatComponent->SetMP(MyChampion->StatComponent->GetStat().MaxMP);
}

void ALOL_PlayerController::DebugLevelUp()
{
	if (!bIsDebugModeEnabled) return;

	if (!MyChampion || !MyChampion->StatComponent)
	{
		return;
	}

	if (!HasAuthority())
	{
		Server_DebugLevelUp();
		return;
	}

	ULOL_StatComponent* Stat = MyChampion->StatComponent;

	if (Stat->GetStat().Level < 18)
	{
		Stat->AddEXP(Stat->GetMaxEXP());
	}
}
void ALOL_PlayerController::Server_DebugLevelUp_Implementation()
{
	if (!bIsDebugModeEnabled) return;
	DebugLevelUp();
}
void ALOL_PlayerController::DebugAddGold()
{
	if (!bIsDebugModeEnabled) return;

	if (!MyChampion || !MyChampion->StatComponent)
	{
		return;
	}

	if (!HasAuthority())
	{
		Server_DebugAddGold();
		return;
	}

	MyChampion->StatComponent->AddGold(5000.f);
}
void ALOL_PlayerController::Server_DebugAddGold_Implementation()
{
	if (!bIsDebugModeEnabled) return;
	DebugAddGold();
}
void ALOL_PlayerController::DebugTeleport()
{
	if (!bIsDebugModeEnabled) return;
	if (!MyChampion)
	{
		return;
	}

	FHitResult HitResult;

	if (!GetHitResultUnderCursor(
		ECC_Visibility,
		false,
		HitResult))
	{
		return;
	}
	bPickingDebugDestination = false;
	RefreshDebugPanel();
	HitResult.ImpactPoint.Z += MyChampion->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
	if (!HasAuthority())
	{
		Server_DebugTeleport(HitResult.ImpactPoint);
		return;
	}

	MyChampion->TeleportTo(
		HitResult.ImpactPoint,
		MyChampion->GetActorRotation()
	);
}
void ALOL_PlayerController::Server_DebugTeleport_Implementation(const FVector& Location)
{
	if (!bIsDebugModeEnabled) return;
	if (!MyChampion)
	{
		return;
	}

	MyChampion->TeleportTo(
		Location,
		MyChampion->GetActorRotation()
	);
}
void ALOL_PlayerController::DebugResetSkillCooldown()
{
	if (!bIsDebugModeEnabled) return;
	if (!MyChampion || !MyChampion->SkillComponent)
		return;

	// 멀티플레이어 환경 권한 체크
	if (!HasAuthority())
	{
		Server_ToggleAutoResetCooldown();
		return;
	}

	// 스위치 토글 (ON <-> OFF)
	bIsAutoResetCooldownActive = !bIsAutoResetCooldownActive;
	RefreshDebugPanel();
	ForceNetUpdate();
	UWorld* World = GetWorld();
	if (!World) return;

	if (bIsAutoResetCooldownActive)
	{
		// 켜지는 순간 즉시 한 번 초기화 후 1초마다 반복 설정 (Looping = true)
		DoAutoResetCooldown();
		World->GetTimerManager().SetTimer(AutoResetCooldownTimerHandle, this, &ALOL_PlayerController::DoAutoResetCooldown, 1.0f, true);
		UE_LOG(LogTemp, Log, TEXT("[DEBUG] Auto Reset Skill Cooldown ON (1초마다 쿨타임 초기화)"));
	}
	else
	{
		// 꺼질 때 타이머 해제
		World->GetTimerManager().ClearTimer(AutoResetCooldownTimerHandle);
		UE_LOG(LogTemp, Log, TEXT("[DEBUG] Auto Reset Skill Cooldown OFF"));
	}
}

void ALOL_PlayerController::Server_ToggleAutoResetCooldown_Implementation()
{
	if (!bIsDebugModeEnabled) return;
	DebugResetSkillCooldown();
}

void ALOL_PlayerController::DoAutoResetCooldown()
{
	if (!MyChampion || !MyChampion->SkillComponent)
	{
		return;
	}

	MyChampion->SkillComponent->DebugResetCooldowns();
	if (MyChampion->SummonerSpellComponent) MyChampion->SummonerSpellComponent->DebugResetCooldowns();
}

void ALOL_PlayerController::DebugReturnToBase()
{
	if (!bIsDebugModeEnabled) return;

	if (!MyChampion)
	{
		return;
	}

	if (!HasAuthority())
	{
		Server_DebugReturnToBase();
		return;
	}

	MyChampion->DebugReturnToBase();
}
void ALOL_PlayerController::Server_DebugReturnToBase_Implementation()
{
	if (!bIsDebugModeEnabled) return;
	DebugReturnToBase();
}
void ALOL_PlayerController::DebugTestVision()
{
	if (!bIsDebugModeEnabled) return;
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DEBUG] F8 - Vision Test is not implemented yet.")
	);
}
void ALOL_PlayerController::DebugResetGame()
{
	const FString MapPath =
		TEXT("/Game/ChampionSelectMap/ChampionSelectMap")
		TEXT("?game=/Game/ChampionSelectMap/MyGM_ChampSelect.MyGM_ChampSelect_C")
		TEXT("?SeamlessTravel");
	// 픽창 레벨로 모든 플레이어 이동
	UE_LOG(LogTemp, Log, TEXT("Lobby seamless traveling to: %s"), *MapPath);
	GetWorld()->ServerTravel(MapPath, true);
}