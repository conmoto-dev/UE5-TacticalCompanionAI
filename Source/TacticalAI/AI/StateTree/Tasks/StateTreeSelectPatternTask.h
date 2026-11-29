#pragma once

#include "CoreMinimal.h"
#include "AI/StateTree/AttackPatternEntry.h"
#include "GameplayTagContainer.h"
#include "Tasks/StateTreeAITask.h"
#include "StateTreeSelectPatternTask.generated.h"

class AActor;

// ==================================================
// 공격 패턴 선택에 필요한 대상, 후보 목록, 추첨 결과
// 攻撃パターン選択に必要なアクター、候補一覧、抽選結果
// ==================================================
USTRUCT()
struct TACTICALAI_API FSelectPatternTaskInstanceData
{
	GENERATED_BODY()

	// 공격 이력과 현재 타깃을 조회할 캐릭터. Context의 Actor에 연결한다.
	// 攻撃履歴と現在のターゲットを取得するキャラクター。ContextのActorに接続する。
	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor = nullptr;

	// 이 상태에서 추첨할 패턴 목록. 패턴마다 거리와 연속 사용에 따른 가중치를 설정한다.
	// このステートで抽選するパターン一覧。距離と連続使用に応じた重みをパターンごとに設定する。
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (TitleProperty = "AbilityTag"))
	TArray<FAttackPatternEntry> Patterns;

	// 선택한 Ability가 교전 거리를 제공하지 않을 때 사용할 접근 거리(cm). 
	// 選んだAbilityが交戦距離を提供しない場合に使う接近距離(cm)。
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.0", Units = "cm"))
	float FallbackEngageDistance = 150.f;

	// 이번에 선택한 공격의 Asset Tag. 이 상태와 하위 상태의 발동 Task가 입력으로 사용한다.
	// 今回選んだ攻撃のAsset Tag。このステートと子ステートの発動Taskが入力として使用する。
	UPROPERTY(VisibleAnywhere, Category = Output)
	FGameplayTag SelectedAbilityTag;

	// 선택한 공격을 시작하기 위한 접근 거리(cm). 하위 상태의 접근 Task가 입력으로 사용한다.
	// 選んだ攻撃を開始するための接近距離(cm)。子ステートの接近Taskが入力として使用する。
	UPROPERTY(VisibleAnywhere, Category = Output, meta = (Units = "cm"))
	float SelectedEngageDistance = 0.f;
};

// ==================================================
// 상태 진입 시 공격 패턴을 한 번 추첨한다. 양수 가중치의 후보가 없으면 실패한다.
// ステート開始時に攻撃パターンを一度抽選する。重みが正の候補がなければ失敗する。
// ==================================================
USTRUCT(meta = (DisplayName = "Select Attack Pattern", Category = "Tactical AI|Combat"))
struct TACTICALAI_API FStateTreeSelectPatternTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FSelectPatternTaskInstanceData;

	FStateTreeSelectPatternTask();

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}

	virtual EStateTreeRunStatus EnterState(
		FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
};
