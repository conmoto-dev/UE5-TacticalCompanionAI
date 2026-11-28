#include "AI/StateTree/Conditions/StateTreeEncounterCondition.h"
#include "Characters/EnemyCharacter.h"
#include "StateTreeExecutionContext.h"

// ==================================================
// 조건 평가 시점에 적의 소속 인카운터와 현재 상태를 확인한다.
// 条件の評価時に、敵が所属するエンカウントと現在の状態を確認する。
// ==================================================
bool FStateTreeEncounterCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// [1] StateTree를 실행 중인 적에서 현재 소속 인카운터를 조회한다.
	// [1] StateTreeを実行中の敵から、現在所属しているエンカウントを取得する。
	const AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(InstanceData.Actor.Get());
	if (!IsValid(Enemy)) return false;

	const AEnemyEncounter* Encounter = Enemy->GetEncounter();
	if (!IsValid(Encounter)) return false;

	// [2] 인카운터가 관리하는 현재 상태를 전이 조건과 비교한다.
	// [2] エンカウントが管理する現在の状態と遷移条件を比較する。
	return Encounter->GetEncounterState() == ExpectedState;
}