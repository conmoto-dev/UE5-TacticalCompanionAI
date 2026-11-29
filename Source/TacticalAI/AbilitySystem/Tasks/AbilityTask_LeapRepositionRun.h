#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AbilityTask_LeapRepositionRun.generated.h"

class ACharacter;

// ==================================================
// 도약 준비 질주의 거리·선회·시간 설정. 거리는 수평 충돌 표면 사이에서 측정한다.
// 跳躍準備の走行距離・旋回・制限時間の設定。距離は水平方向のコリジョン表面間で測る。
// ==================================================
USTRUCT(BlueprintType)
struct TACTICALAI_API FLeapRepositionRunSettings
{
	GENERATED_BODY()

	// 도약할 수 있는 최소 거리(cm).
	// 跳躍を開始できる最短距離(cm)。
	UPROPERTY(EditAnywhere, Category = "Leap Window", meta = (ClampMin = "0.0", Units = "cm"))
	float MinLeapDistance = 300.f;

	// 도약할 수 있는 최대 거리(cm).
	// 跳躍を開始できる最長距離(cm)。
	UPROPERTY(EditAnywhere, Category = "Leap Window", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxLeapDistance = 550.f;

	// 몸의 정면과 타겟 방향 사이에 허용할 각도(도).
	// 正面とターゲット方向の許容角度(度)。
	UPROPERTY(EditAnywhere, Category = "Leap Window", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float AlignAngle = 15.f;

	// 질주 중 최대 보행 속도(cm/s).
	// 走行中の最大歩行速度(cm/s)。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "1.0"))
	float RunSpeed = 800.f;

	// 최대 질주 속도에서의 조향 반경(cm). 클수록 넓게 돈다.
	// 最大走行速度での操舵半径(cm)。大きいほど外側を回る。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "1.0", Units = "cm"))
	float TurnRadius = 250.f;

	// 타겟 반대 방향에서 좌우로 벌릴 이탈 각도(도).
	// ターゲットの反対方向から左右にずらす離脱角度(度)。
	UPROPERTY(EditAnywhere, Category = "Exit", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float ExitAngle = 35.f;

	// 최대 도약 거리 바깥으로 더 확보할 거리(cm).
	// 最大跳躍距離の外側に確保する余裕(cm)。
	UPROPERTY(EditAnywhere, Category = "Exit", meta = (ClampMin = "0.0", Units = "cm"))
	float ExitMargin = 100.f;

	// 타겟이 따라붙어도 선회를 시작할 이탈 제한 시간(초).
	// 追走されても旋回に移るまでの離脱制限時間(秒)。
	UPROPERTY(EditAnywhere, Category = "Exit", meta = (ClampMin = "0.01", Units = "s"))
	float MaxExitTime = 1.1f;

	// 도약 조건이 성립하지 않을 때 준비 질주를 종료할 총 시간(초).
	// 跳躍条件が成立しない場合に準備走行を打ち切る総時間(秒)。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "0.01", Units = "s"))
	float MaxRunTime = 4.f;
};

// ==================================================
// 도약 전 이탈·선회·재진입 이동. 준비 결과를 받은 GA가 몽타주를 시작한다.
// 跳躍前の離脱・旋回・再進入を担当し、結果を受けたGAがモンタージュを開始する。
// ==================================================
UCLASS()
class TACTICALAI_API UAbilityTask_LeapRepositionRun : public UAbilityTask
{
	GENERATED_BODY()

public:
	// GA는 결과를 바인딩한 뒤 ReadyForActivation을 호출한다.
	// GAは結果をバインドしてからReadyForActivationを呼ぶ。
	static UAbilityTask_LeapRepositionRun* CreateLeapRepositionRun(UGameplayAbility* OwningAbility,
		AActor* TargetActor, const FLeapRepositionRunSettings& InSettings);

	DECLARE_DELEGATE_OneParam(FRunFinished, bool /* bReadyToLeap */);
	FRunFinished OnRunFinished;

protected:
	virtual void Activate() override;
	virtual void TickTask(float DeltaTime) override;
	virtual void OnDestroy(bool bAbilityEnded) override;

private:
	enum class ERunPhase : uint8 { Exit, Turn, Approach };

	bool IsTargetAvailable() const;
	bool BeginExit(double TargetYaw, double SurfaceDistance);
	void FinishRun(bool bReadyToLeap);
	void RestoreMovement();

	TWeakObjectPtr<ACharacter> Runner;
	TWeakObjectPtr<AActor> Target;
	FLeapRepositionRunSettings Settings;
	ERunPhase Phase = ERunPhase::Exit;
	float Elapsed = 0.f;
	double Heading = 0.0;
	double TurnSign = 1.0;
	bool bHasMovementOverride = false;
	float PreviousWalkSpeed = 0.f;
	bool bPreviousOrientToMovement = false;
	bool bPreviousUseControllerYaw = false;
	bool bPreviousUseDesiredRotation = false;
};
