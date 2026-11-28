#pragma once

#include "CoreMinimal.h"
#include "Tasks/StateTreeAITask.h"
#include "StateTreePlayMontageTask.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;

// ==================================================
// 캐릭터 몽타주 재생 Task의 실행별 데이터.
// キャラクターのモンタージュ再生Taskの実行データ。
// ==================================================
USTRUCT()
struct TACTICALAI_API FPlayMontageTaskInstanceData
{
	GENERATED_BODY()

	// 몽타주를 재생할 캐릭터. StateTree의 Actor 컨텍스트에 연결한다.
	// モンタージュを再生するキャラクター。StateTreeのActorコンテキストに接続する。
	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<ACharacter> Character = nullptr;

	// 이 상태에서 한 번 재생할 몽타주.
	// この状態で1回再生するモンタージュ。
	UPROPERTY(EditAnywhere, Category = Parameter)
	TObjectPtr<UAnimMontage> Montage = nullptr;

	// ==================================================
	// 이번 재생의 종료 확인 및 상태 이탈 시 정리에 사용한다.
	// 今回の再生の終了確認と、状態終了時の後処理に使用する。
	// ==================================================
	TWeakObjectPtr<UAnimInstance> AnimInstance;
	int32 MontageInstanceID = INDEX_NONE;
	TSharedPtr<EStateTreeRunStatus> RunResult;
};

// ==================================================
// 캐릭터 몽타주를 한 번 재생하고 종료 결과를 반환한다.
// キャラクターのモンタージュを1回再生し、終了結果を返す。
// ==================================================
USTRUCT(meta = (DisplayName = "Play Character Montage", Category = "Tactical AI|Animation"))
struct TACTICALAI_API FStateTreePlayMontageTask : public FStateTreeAIActionTaskBase
{
	GENERATED_BODY()

	using FInstanceDataType = FPlayMontageTaskInstanceData;

	FStateTreePlayMontageTask();

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}

	virtual EStateTreeRunStatus EnterState(
		FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;

	virtual EStateTreeRunStatus Tick(
		FStateTreeExecutionContext& Context,
		const float DeltaTime) const override;

	virtual void ExitState(
		FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
};