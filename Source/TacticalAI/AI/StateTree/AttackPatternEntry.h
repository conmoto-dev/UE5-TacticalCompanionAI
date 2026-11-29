#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "GameplayTagContainer.h"
#include "AttackPatternEntry.generated.h"

// ==================================================
// StateTree에서 추첨할 공격 패턴 하나의 식별 태그와 가중치 설정.
// StateTreeで抽選する攻撃パターン一つ分の識別タグと重み設定。
// ==================================================
USTRUCT(BlueprintType)
struct TACTICALAI_API FAttackPatternEntry
{
	GENERATED_BODY()

	// 공격 GA의 Asset Tag. 공격 이력 조회와 어빌리티 발동에 같은 태그를 사용한다.
	// 攻撃GAのAsset Tag。使用履歴の照会とアビリティの発動に同じタグを使う。
	UPROPERTY(EditAnywhere, Category = "Attack Pattern", meta = (Categories = "Ability.Attack"))
	FGameplayTag AbilityTag;

	// 거리와 연속 사용 횟수를 반영하기 전의 가중치. 0이면 추첨에서 제외한다.
	// 距離と連続使用回数を反映する前の重み。0の場合は抽選対象から外れる。
	UPROPERTY(EditAnywhere, Category = "Attack Pattern", meta = (ClampMin = "0.0"))
	float BaseWeight = 1.f;

	// 연속 사용 1회당 남길 가중치의 비율. 0이면 연속 사용 금지, 1이면 감쇠 없음.
	// 連続使用1回ごとに残す重みの割合。0なら連続使用を禁止し、1なら減衰しない。
	UPROPERTY(EditAnywhere, Category = "Attack Pattern", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RepeatMultiplier = 1.f;

	// X는 타깃까지의 거리(cm), Y는 가중치 배율. 미설정 시 1, 음수는 0으로 처리한다.
	// Xはターゲットまでの距離(cm)、Yは重みの倍率。未設定時は1、負の値は0として扱う。
	UPROPERTY(EditAnywhere, Category = "Attack Pattern")
	FRuntimeFloatCurve DistanceWeightCurve;

	// ==================================================
	// 선택 시점의 거리와 이 패턴의 연속 사용 횟수로 추첨 가중치를 계산한다.
	// 選択時の距離とこのパターンの連続使用回数から抽選の重みを求める。
	// ==================================================
	float CalculateWeight(float TargetDistanceCm, int32 ConsecutiveUseCount) const
	{
		// [1] 거리 커브의 음수 구간은 선택 가중치 0으로 처리한다.
		// [1] 距離カーブが負になる区間では選択の重みを0にする。
		const float DistanceMultiplier = FMath::Max(0.f, DistanceWeightCurve.GetRichCurveConst()->Eval(TargetDistanceCm, 1.f));

		// [2] 직전에 사용하지 않은 후보에는 반복 감쇠를 적용하지 않는다.
		// [2] 直前に使用していない候補には連続使用による減衰を適用しない。
		const float RepeatWeight = ConsecutiveUseCount > 0
			? FMath::Pow(RepeatMultiplier, static_cast<float>(ConsecutiveUseCount))
			: 1.f;
		return BaseWeight * DistanceMultiplier * RepeatWeight;
	}
};
