#include "Controllers/EnemyAIController.h"
#include "Components/StateTreeAIComponent.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "AI/CrowdAvoidanceTypes.h"
#include "GameFramework/Pawn.h"

AEnemyAIController::AEnemyAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(
		TEXT("PathFollowingComponent")))
{
	// [1] StateTree 실행 컴포넌트를 생성하고 BrainComponent로 지정한다.
	// [1] StateTree実行コンポーネントを生成し、BrainComponentに設定する。
	StateTreeComponent =
		CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeComponent"));
	BrainComponent = StateTreeComponent;

	// [2] 시작 조건을 Controller에서 확인하도록 자동 실행을 끈다.
	// [2] Controller側で開始条件を確認するため、自動実行を無効にする。
	StateTreeComponent->SetStartLogicAutomatically(false);
	bStartAILogicOnPossess = false;
}

void AEnemyAIController::BeginPlay()
{
	Super::BeginPlay();
	
	TryStartStateTree();
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// [1] 이 적 종류의 회피 그룹을 적용한다.
	// [1] この敵種の回避グループを適用する。
	ApplyCrowdAvoidanceGroups();

	// [2] Controller 준비가 끝났으면 행동을 시작한다.
	// [2] Controllerの準備が完了していれば行動を開始する。
	TryStartStateTree();
}

// 빙의 해제.
// Possess解除。
void AEnemyAIController::OnUnPossess()
{
	// [1] Pawn 연결을 해제하기 전에 실행 중인 행동을 정리한다.
	// [1] Pawnとの接続を解除する前に、実行中の行動を終了する。
	if (StateTreeComponent)
	{
		StateTreeComponent->StopLogic(TEXT("敵PawnのPossess解除"));
	}

	// [2] 행동 종료 후 부모의 빙의 해제 처리를 수행한다.
	// [2] 行動終了後、親のPossess解除処理を実行する。
	Super::OnUnPossess();
}

void AEnemyAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Controller 종료 시 실행 중인 행동을 정리한다.
	// Controller終了時に実行中の行動を終了する。
	if (StateTreeComponent)
	{
		StateTreeComponent->StopLogic(TEXT("敵Controllerの終了"));
	}

	Super::EndPlay(EndPlayReason);
}

// ==================================================
// StateTree 시작.
// Controller 시작과 Pawn 연결을 확인하고 중복 실행을 방지한다.
//
// StateTreeの開始。
// Controllerの開始とPawnの接続を確認し、重複実行を防ぐ。
// ==================================================
void AEnemyAIController::TryStartStateTree()
{
	// [1] 실행에 필요한 Controller와 Pawn의 상태를 확인한다.
	// [1] 実行に必要なControllerとPawnの状態を確認する。
	if (!HasActorBegunPlay() || !IsValid(GetPawn())) return;
	if (!StateTreeComponent) return;

	if (StateTreeComponent->IsRunning() || StateTreeComponent->IsPaused())
	{
		return;
	}

	// [2] 컴포넌트에 설정된 StateTree와 파라미터로 실행한다.
	// [2] コンポーネントに設定されたStateTreeとパラメータで実行する。
	StateTreeComponent->StartLogic();
}

// ==================================================
// Detour Crowd 회피 그룹 적용.
// Detour Crowd回避グループの適用。
// ==================================================
void AEnemyAIController::ApplyCrowdAvoidanceGroups()
{
	UCrowdFollowingComponent* Crowd =
		Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd) return;

	// [1] 모든 적은 Enemy 그룹에 속한다.
	// [1] 全ての敵はEnemyグループに属する。
	Crowd->SetAvoidanceGroup(CrowdGroupBits::Enemy);

	// [2] 파티 회피 여부에 따라 파티 그룹을 피할지 무시할지 정한다. 적끼리는 항상 피한다.
	// [2] パーティ回避の有無に応じて、パーティグループを回避するか無視するか決める。敵同士は常に回避する。
	if (bAvoidPartyMembers)
	{
		Crowd->SetGroupsToAvoid(CrowdGroupBits::Enemy | CrowdGroupBits::PartyAll);
		Crowd->SetGroupsToIgnore(0);
	}
	else
	{
		Crowd->SetGroupsToAvoid(CrowdGroupBits::Enemy);
		Crowd->SetGroupsToIgnore(CrowdGroupBits::PartyAll);
	}
}