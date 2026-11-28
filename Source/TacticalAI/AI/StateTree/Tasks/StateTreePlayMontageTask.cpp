#include "AI/StateTree/Tasks/StateTreePlayMontageTask.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "StateTreeExecutionContext.h"

FStateTreePlayMontageTask::FStateTreePlayMontageTask()
{
	bShouldCallTick = true;
	bShouldCopyBoundPropertiesOnTick = false;
	bShouldCopyBoundPropertiesOnExitState = false;
	bShouldStateChangeOnReselect = true;
}

// ==================================================
// 상태 진입 시 몽타주를 재생하고 이번 재생의 종료 결과를 기록한다.
// 状態開始時にモンタージュを再生し、今回の再生の終了結果を記録する。
// ==================================================
EStateTreeRunStatus FStateTreePlayMontageTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// [1] 캐릭터 메시에서 이번 재생을 담당할 AnimInstance를 얻는다.
	// [1] キャラクターのMeshから今回の再生を担当するAnimInstanceを取得する。
	ACharacter* Character = InstanceData.Character.Get();
	UAnimMontage* Montage = InstanceData.Montage.Get();
	if (!IsValid(Character) || !IsValid(Montage)) return EStateTreeRunStatus::Failed;

	USkeletalMeshComponent* Mesh = Character->GetMesh();
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (!IsValid(AnimInstance)) return EStateTreeRunStatus::Failed;

	// [2] 지정한 몽타주를 재생한다. 다른 Slot Group의 몽타주는 계속 재생한다.
	// [2] 指定したモンタージュを再生する。他のSlot Groupのモンタージュは再生を継続する。
	const float PlayResult = AnimInstance->Montage_Play(
		Montage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false);
	if (PlayResult <= 0.f) return EStateTreeRunStatus::Failed;

	FAnimMontageInstance* Playback = AnimInstance->GetActiveInstanceForMontage(Montage);
	if (!Playback) return EStateTreeRunStatus::Failed;

	InstanceData.AnimInstance = AnimInstance;
	InstanceData.MontageInstanceID = Playback->GetInstanceID();
	InstanceData.RunResult = MakeShared<EStateTreeRunStatus>(EStateTreeRunStatus::Running);

	// [3] 종료 결과만 기록한다. 상태 전이는 StateTree의 Tick에서 처리한다.
	// [3] 終了結果のみ記録する。状態遷移はStateTreeのTickで処理する。
	const TWeakPtr<EStateTreeRunStatus> WeakResult = InstanceData.RunResult;

	FOnMontageEnded OnMontageEnded;
	OnMontageEnded.BindLambda([WeakResult](UAnimMontage*, bool bInterrupted)
	{
		if (const TSharedPtr<EStateTreeRunStatus> Result = WeakResult.Pin())
		{
			*Result = bInterrupted
				? EStateTreeRunStatus::Failed
				: EStateTreeRunStatus::Succeeded;
		}
	});

	AnimInstance->Montage_SetEndDelegate(OnMontageEnded, Montage);
	return EStateTreeRunStatus::Running;
}

// ==================================================
// 재생 중에는 대기하고, 종료 콜백이 기록한 결과를 반환한다.
// 再生中は待機し、終了コールバックが記録した結果を返す。
// ==================================================
EStateTreeRunStatus FStateTreePlayMontageTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
	if (!InstanceData.RunResult.IsValid()) return EStateTreeRunStatus::Failed;

	const EStateTreeRunStatus Status = *InstanceData.RunResult;
	if (Status != EStateTreeRunStatus::Running) return Status;

	// 재생 인스턴스가 먼저 제거된 경우 대기를 종료한다.
	// 再生インスタンスが先に破棄された場合は待機を終了する。
	UAnimInstance* AnimInstance = InstanceData.AnimInstance.Get();
	if (!AnimInstance || !AnimInstance->GetMontageInstanceForID(InstanceData.MontageInstanceID))
	{
		return EStateTreeRunStatus::Failed;
	}

	return EStateTreeRunStatus::Running;
}

// ==================================================
// 상태를 벗어나면 이 Task가 시작한 재생만 중단한다.
// 状態を抜けるときは、このTaskが開始した再生のみ停止する。
// ==================================================
void FStateTreePlayMontageTask::ExitState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// [1] 중단으로 발생하는 종료 콜백이 이전 실행 결과에 접근하지 않게 한다.
	// [1] 停止時の終了コールバックから以前の実行結果にアクセスできないようにする。
	InstanceData.RunResult.Reset();

	// [2] 같은 에셋을 다시 재생한 경우에는 새 재생을 유지한다.
	// [2] 同じアセットが再度再生された場合は、新しい再生を継続する。
	UAnimInstance* AnimInstance = InstanceData.AnimInstance.Get();
	UAnimMontage* Montage = InstanceData.Montage.Get();
	if (AnimInstance && Montage)
	{
		const FAnimMontageInstance* ActivePlayback =
			AnimInstance->GetActiveInstanceForMontage(Montage);

		if (ActivePlayback && ActivePlayback->GetInstanceID() == InstanceData.MontageInstanceID)
		{
			AnimInstance->Montage_Stop(Montage->BlendOut.GetBlendTime(), Montage);
		}
	}

	InstanceData.AnimInstance.Reset();
	InstanceData.MontageInstanceID = INDEX_NONE;
}