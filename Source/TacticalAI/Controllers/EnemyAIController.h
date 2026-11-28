#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class UStateTreeAIComponent;

// ==================================================
// 적 AI Controller.
// 일반 적과 보스의 StateTree 실행 수명을 관리한다.
//
// 敵AI Controller。
// 通常敵とボスのStateTree実行ライフサイクルを管理する。
// ==================================================
UCLASS(Blueprintable)
class TACTICALAI_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ==================================================
	// StateTree 실행 관리.
	// Controller 시작과 Pawn 빙의가 완료된 경우 실행한다.
	//
	// StateTree実行管理。
	// Controllerの開始とPawnのPossessが完了した場合に実行する。
	// ==================================================
	void TryStartStateTree();

	// 적 행동을 실행하는 컴포넌트. 실행할 StateTree는 Controller BP에서 설정한다.
	// 敵の行動を実行するコンポーネント。実行するStateTreeはController BPで設定する。
	UPROPERTY(VisibleAnywhere, Category = "AI|StateTree")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
	
	// ==================================================
	// Detour Crowd 회피 그룹
	// 모든 적은 Enemy 그룹에 속하고 서로 피한다.
	// 파티를 피할지는 적 종류별 Controller BP에서 정한다.
	// 충돌(캡슐)이 아니라 경로 이동 중의 회피 속도에만 영향을 준다.
	//
	// Detour Crowd回避グループ。
	// 全ての敵はEnemyグループに属し、互いに回避する。
	// パーティを回避するかは敵種ごとのController BPで決める。
	// 衝突（カプセル）ではなく、経路移動中の回避速度にのみ影響する。
	// ==================================================
	void ApplyCrowdAvoidanceGroups();

	// 경로 이동 중 파티(플레이어·동료)를 피할지 여부. 끄면 파티를 무시하고 경로를 그대로 진행한다.
	// 대형 보스처럼 파티 사이를 밀고 들어가는 적은 끈다.
	// 経路移動中にパーティ（プレイヤー・仲間）を回避するか。オフならパーティを無視して経路通りに進む。
	// 大型ボスのようにパーティの間を押し進む敵はオフにする。
	UPROPERTY(EditDefaultsOnly, Category = "AI|Crowd")
	bool bAvoidPartyMembers = true;
};