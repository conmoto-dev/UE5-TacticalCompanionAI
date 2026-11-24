#pragma once

#include "CoreMinimal.h"

#include "Characters/TacticalCharacterBase.h"
#include "EnemyCharacter.generated.h"

class UEnemyFormationStrategy;
class AEnemyEncounter;
class UEnemyTargetSelectorComponent;
class UTargetSelectorComponent;
class UCombatHealthComponent;

// =========================================================================
// 적 캐릭터 베이스.
// 敵キャラクター基底。
// =========================================================================
UCLASS()
class TACTICALAI_API AEnemyCharacter : public ATacticalCharacterBase
{
	GENERATED_BODY()

public:
	AEnemyCharacter();

	// ==================================================
	// Encounter Membership
	//
	// 인카운터의 멤버 등록 처리에서 소속을 설정한다.
	// 적 타겟 셀렉터와 행동 처리는 소속 인카운터를 조회한다.
	//
	// エンカウンターのメンバー登録処理で所属を設定する。
	// 敵ターゲットセレクタと行動処理は所属エンカウンターを参照する。
	// ==================================================
	void SetEncounter(AEnemyEncounter* InEncounter);
	AEnemyEncounter* GetEncounter() const;
	
	// =========================================================================
	// 개별 공격 행동에서 참고할 선호 교전 사거리.
	//
	// Formation Layout 계층은 이 값을 직접 읽지 않는다.
	// Target Policy, Attack State, Return 판단 같은
	// 전투 실행 계층에서 참고할 수 있는 적 종류의 성향 값이다.
	//
	// 個別攻撃行動で参照する選好交戦距離。
	//
	// Formation Layout層はこの値を直接読まない。
	// Target Policy・Attack State・Return判断など、
	// 戦闘実行レイヤーが参照できる敵種の傾向値。
	// =========================================================================
	float GetAttackRange() const
	{
		return AttackRange;
	}

	// =========================================================================
	// 도주 발동 체력 비율.
	//
	// Formation Override는 이 값을 덮어쓰지 않는다.
	// 실제 도주 실행 여부는 행동 계층에서 판단한다.
	//
	// 退却開始の体力割合。
	//
	// Formation Overrideはこの値を上書きしない。
	// 実際に退却するかどうかは行動レイヤーで判断する。
	// =========================================================================
	float GetFleeHealthRatio() const
	{
		return FleeHealthRatio;
	}

	// 게터는 베이스 타입 — 소비자(동료 컨텍스트 수집·추후 행동)가 진영 자식을 모르게.
	// getterは基底型 — 消費側が陣営子クラスを知らないように。
	UTargetSelectorComponent* GetTargetSelector() const;

protected:
	/** 타겟 선정 컴포넌트. 정책 조합·가중치는 적 BP에서 편집. */
	/** ターゲット選定コンポーネント。ポリシー構成は敵BPで編集。 */
	UPROPERTY(VisibleAnywhere, Category = "Targeting")
	TObjectPtr<UEnemyTargetSelectorComponent> TargetSelector;
	
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 이 적의 전투 HP를 감시하고 사망 상태를 확정한다.
	// この敵の戦闘HPを監視し、死亡状態を確定する。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat Health")
	TObjectPtr<UCombatHealthComponent> CombatHealthComponent;
	
private:
	// 소속 인카운터의 약참조. 인카운터가 유효하지 않으면 조회 시 nullptr를 반환한다.
	// 所属エンカウンターへの弱参照。有効でない場合、取得時にnullptrを返す。
	TWeakObjectPtr<AEnemyEncounter> OwningEncounter;
	
	// ==================================================
	// 사망 확정 시 소속 인카운터에 멤버 사망을 통지한다.
	// 死亡確定時に所属エンカウンターへメンバーの死亡を通知する。
	// ==================================================
	UFUNCTION()
	void HandleDeathStarted();
	
	// =========================================================================
	// 적 종류의 전투 성향.
	//
	// 적 종류가 가지는 개별 전투 판단용 기본값이다.
	// Formation Override는 공간 배치 정책만 덮어쓰며,
	// 이 전투 성향 값은 덮어쓰지 않는다.
	//
	// 敵種の戦闘傾向。
	//
	// 敵種が持つ個別戦闘判断用の基本値。
	// Formation Overrideは空間配置方針だけを上書きし、
	// この戦闘傾向値は上書きしない。
	// =========================================================================

	// 선호 교전 사거리.
	// 개별 공격/이탈 판단에서 참고하는 적 종류의 전투 성향 값이다.
	//
	// 選好交戦距離。
	// 個別攻撃・離脱判断で参照する敵種の戦闘傾向値。
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "敵AI|戦闘傾向",
		meta = (
			AllowPrivateAccess = "true",
			ClampMin = "0.0",
			DisplayName = "選好交戦距離"))
	float AttackRange = 200.0f;

	// 도주 발동 체력 비율.
	// 0이면 끝까지 싸우는 종류로 해석한다.
	//
	// 退却を開始する体力割合。
	// 0の場合は最後まで戦う敵種として扱う。
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "敵AI|戦闘傾向",
		meta = (
			AllowPrivateAccess = "true",
			ClampMin = "0.0",
			ClampMax = "1.0",
			DisplayName = "退却開始体力割合"))
	float FleeHealthRatio = 0.0f;
};