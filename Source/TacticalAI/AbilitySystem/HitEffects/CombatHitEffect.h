#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Misc/Optional.h"
#include "UObject/Object.h"
#include "CombatHitEffect.generated.h"

class AActor;
class UAbilitySystemComponent;

// ==================================================
// 대상 한 명의 적중 정보. 피해 적용 전에 기록하고 효과 호출 중에만 사용한다.
// 対象1体分のヒット情報。ダメージ適用前に記録し、効果の呼び出し中だけ使用する。
// ==================================================
struct TACTICALAI_API FCombatHitContext
{
	// 피해 적용 중 액터가 파괴될 수 있으므로 효과 실행 시 유효성을 확인한다.
	// ダメージ適用中にActorが破棄される場合があるため、効果実行時に有効性を確認する。
	TWeakObjectPtr<AActor> Instigator;
	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<UAbilitySystemComponent> SourceASC;
	TWeakObjectPtr<UAbilitySystemComponent> TargetASC;

	// 적중 당시 대상의 월드 위치와 공격 판정에서 결정한 충격 방향(단위 벡터).
	// ヒット時の対象のワールド位置と、攻撃判定で決めた衝撃方向（単位ベクトル）。
	FVector TargetLocation = FVector::ZeroVector;
	FVector ImpactDirection = FVector::ZeroVector;

	// 0은 가장자리에 스친 경우, 1은 정통으로 맞은 경우.
	// 0はかすり当たり、1は直撃。
	float NormalizedImpactStrength = 1.f;

	// 적중 구간의 수평 속도(cm/s). 측정할 수 없으면 값을 설정하지 않는다.
	// ヒット区間の水平速度(cm/s)。計測できない場合は未設定のままにする。
	TOptional<float> ImpactSpeed;
};

// ==================================================
// 공격 BP에서 효과별 설정을 편집한다. 대상별 실행 상태는 보관하지 않는다.
// 攻撃BPで効果ごとの設定を編集する。対象ごとの実行状態は保持しない。
// ==================================================
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class TACTICALAI_API UCombatHitEffect : public UObject
{
	GENERATED_BODY()

public:
	// ==================================================
	// 적중 정보와 이 공격에 설정된 값으로 대상 한 명에게 효과를 적용한다.
	// ヒット情報とこの攻撃の設定値を使い、対象1体に効果を適用する。
	// ==================================================
	virtual void Apply(const FCombatHitContext& Context) const
		PURE_VIRTUAL(UCombatHitEffect::Apply, );
};