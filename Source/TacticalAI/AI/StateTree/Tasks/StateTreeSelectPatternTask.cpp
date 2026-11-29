#include "AI/StateTree/Tasks/StateTreeSelectPatternTask.h"

#include "AbilitySystem/TacticalAbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/Components/AttackPatternHistoryComponent.h"
#include "AI/Targeting/TargetSelectorComponent.h"
#include "GameFramework/Actor.h"
#include "StateTreeExecutionContext.h"

FStateTreeSelectPatternTask::FStateTreeSelectPatternTask()
{
	bShouldCallTick = false;
	bShouldCopyBoundPropertiesOnTick = false;
	bShouldCopyBoundPropertiesOnExitState = false;
	bShouldStateChangeOnReselect = true;
	bConsideredForCompletion = false;
}

// ==================================================
// 현재 거리와 패턴별 연속 사용 횟수로 다음 공격의 태그를 선택한다.
// 現在の距離とパターンごとの連続使用回数から次の攻撃のタグを選ぶ。
// ==================================================
EStateTreeRunStatus FStateTreeSelectPatternTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// [1] 재진입 시 이전 선택을 지우고, 이번 추첨에 필요한 타깃과 공격 이력을 조회한다.
	// [1] 再進入時に前回の選択を消去し、今回の抽選に必要なターゲットと攻撃履歴を取得する。
	InstanceData.SelectedAbilityTag = FGameplayTag();
	InstanceData.SelectedEngageDistance = InstanceData.FallbackEngageDistance;
	const AActor* Actor = InstanceData.Actor.Get();
	if (!IsValid(Actor)) return EStateTreeRunStatus::Failed;

	const UTargetSelectorComponent* Selector = Actor->FindComponentByClass<UTargetSelectorComponent>();
	const AActor* Target = Selector ? Selector->GetCurrentTarget() : nullptr;
	const UAttackPatternHistoryComponent* History = Actor->FindComponentByClass<UAttackPatternHistoryComponent>();
	if (!IsValid(Target) || !History) return EStateTreeRunStatus::Failed;

	// [2] 타깃과의 수평 거리에서 양쪽 충돌 반경을 뺀다. 겹친 상태는 거리 0으로 평가한다.
	// [2] ターゲットとの水平距離から双方の衝突半径を引く。重なっている場合は距離0として評価する。
	const double SurfaceDistance = FVector::Dist2D(Actor->GetActorLocation(), Target->GetActorLocation())
		- Actor->GetSimpleCollisionRadius() - Target->GetSimpleCollisionRadius();
	const float TargetDistanceCm = static_cast<float>(FMath::Max(0.0, SurfaceDistance));

	// [3] 각 패턴의 가중치를 한 번만 계산하고, 양수인 후보의 누적 가중치를 기록한다.
	// [3] 各パターンの重みを一度だけ計算し、正の重みを持つ候補の累積値を記録する。
	TArray<TPair<FGameplayTag, double>, TInlineAllocator<8>> Candidates;
	double TotalWeight = 0.0;
	for (const FAttackPatternEntry& Pattern : InstanceData.Patterns)
	{
		if (!Pattern.AbilityTag.IsValid()) continue;
		const int32 RepeatCount = History->GetConsecutiveUseCount(Pattern.AbilityTag);
		const float Weight = Pattern.CalculateWeight(TargetDistanceCm, RepeatCount);
		if (Weight <= 0.f || !FMath::IsFinite(Weight)) continue;

		TotalWeight += Weight;
		Candidates.Emplace(Pattern.AbilityTag, TotalWeight);
	}
	if (Candidates.IsEmpty()) return EStateTreeRunStatus::Failed;

	// [4] 누적 구간을 한 번 추첨한다. 난수가 상한과 같으면 마지막 유효 후보를 사용한다.
	// [4] 累積区間から一度抽選する。乱数が上限と一致した場合は最後の有効候補を使用する。
	const double Roll = FMath::FRand() * TotalWeight;
	InstanceData.SelectedAbilityTag = Candidates.Last().Key;
	for (const auto& [AbilityTag, CumulativeWeight] : Candidates)
	{
		if (Roll < CumulativeWeight)
		{
			InstanceData.SelectedAbilityTag = AbilityTag;
			break;
		}
	}

	// [5] 선택한 Ability가 제공하는 교전 거리를 출력한다. 제공하지 않으면 대체 거리를 유지한다.
	// [5] 選んだAbilityが提供する交戦距離を出力する。提供しない場合は代替距離を維持する。
	const UTacticalAbilitySystemComponent* AbilitySystem = Cast<UTacticalAbilitySystemComponent>(
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	float EngageDistance = 0.f;
	if (AbilitySystem && AbilitySystem->TryGetAbilityEngageDistance(InstanceData.SelectedAbilityTag, EngageDistance))
	{
		InstanceData.SelectedEngageDistance = EngageDistance;
	}
	return EStateTreeRunStatus::Succeeded;
}
