#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "Enemies/Encounter/EnemyEncounter.h"
#include "StateTreeEncounterCondition.generated.h"

class AActor;

// ==================================================
// 인카운터 상태를 확인할 적 캐릭터.
// エンカウントの状態を確認する敵キャラクター。
// ==================================================
USTRUCT()
struct TACTICALAI_API FEncounterConditionInstanceData
{
	GENERATED_BODY()

	// 이 StateTree를 실행하는 적 Pawn. 소속 인카운터를 조회할 때 사용한다.
	// このStateTreeを実行する敵Pawn。所属するエンカウントの取得に使用する。
	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor = nullptr;
};

// ==================================================
// 적이 소속된 인카운터의 현재 상태를 지정한 상태와 비교한다.
// 敵が所属するエンカウントの現在の状態と、指定した状態を比較する。
// ==================================================
USTRUCT(meta = (DisplayName = "Enemy Encounter State", Category = "Tactical AI|Combat"))
struct TACTICALAI_API FStateTreeEncounterCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEncounterConditionInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}

	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	// 소속 인카운터가 이 상태일 때 조건을 만족한다.
	// 所属するエンカウントがこの状態のとき、条件を満たす。
	UPROPERTY(EditAnywhere, Category = Condition)
	EEnemyEncounterState ExpectedState = EEnemyEncounterState::Engaged;
};