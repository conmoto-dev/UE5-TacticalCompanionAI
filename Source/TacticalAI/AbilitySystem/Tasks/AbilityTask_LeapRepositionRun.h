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

	// 도약할 수 있는 최대 거리(cm). 실행 시 GA가 도약 몽타주의 비거리로 상한을 제한한다.
	// 跳躍を開始できる最長距離(cm)。実行時はGAが跳躍モンタージュの飛距離で上限を制限する。
	UPROPERTY(EditAnywhere, Category = "Leap Window", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxLeapDistance = 550.f;

	// 몸의 정면과 타겟 방향 사이에 허용할 각도(도).
	// 正面とターゲット方向の許容角度(度)。
	UPROPERTY(EditAnywhere, Category = "Leap Window", meta = (ClampMin = "0.0", ClampMax = "89.0", Units = "deg"))
	float AlignAngle = 15.f;

	// 질주 중 최대 보행 속도(cm/s).
	// 走行中の最大歩行速度(cm/s)。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunSpeed = 1200.f;

	// 최대 질주 속도에서의 조향 반경(cm). 클수록 넓게 돈다. 최대 선회 속도는 RunSpeed / TurnRadius.
	// 最大走行速度での操舵半径(cm)。大きいほど外側を回る。最大旋回速度はRunSpeed / TurnRadius。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "1.0", Units = "cm"))
	float TurnRadius = 450.f;

	// 선회 방향을 뒤집기 위해 조준점이 반대편으로 넘어가야 하는 각도(도). 작을수록 쉽게 뒤집힌다.
	// 旋回方向を反転させるために照準点が反対側へ越えるべき角度(度)。小さいほど反転しやすい。
	UPROPERTY(EditAnywhere, Category = "Run", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float TurnSideHysteresis = 30.f;

	// 조준점을 타겟 진행 방향으로 앞당기는 시간(초). 0이면 타겟의 현재 위치를 조준한다.
	// 照準点をターゲットの進行方向へ先行させる時間(秒)。0ならターゲットの現在位置を狙う。
	UPROPERTY(EditAnywhere, Category = "Aim", meta = (ClampMin = "0.0", Units = "s"))
	float LeadTime = 0.5f;

	// 조준점을 앞당기는 최대 거리(cm).
	// 照準点を先行させる最大距離(cm)。
	UPROPERTY(EditAnywhere, Category = "Aim", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxLeadDistance = 300.f;

	// 타겟 반대 방향에서 좌우로 벌릴 이탈 각도(도).
	// ターゲットの反対方向から左右にずらす離脱角度(度)。
	UPROPERTY(EditAnywhere, Category = "Exit", meta = (ClampMin = "0.0", ClampMax = "89.0", Units = "deg"))
	float ExitAngle = 35.f;

	// 시작 시 이탈 경로를 검사하는 길이에 더할 여유(cm).
	// 開始時に離脱経路を調べる長さに加える余裕(cm)。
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
//
//   Exit     : 고정 방위로 직진. 지금 선회할 경우 조준점을 정면으로 보는 시점의 거리(접선 거리)가
//              도약 창 중앙 이상이면 Turn
//   Turn     : 최대 선회 속도로 회전. 방향은 Turn 진입 시 방위 오차의 부호로 정하고,
//              조준점이 반대편으로 TurnSideHysteresis 이상 넘어갔을 때만 반전
//   Approach : 조준점 방위를 추종하고, 실제 몸 방향과 거리로 도약 가능 여부를 판정
//
// 실행 중에만 MaxWalkSpeed·MaxAcceleration·회전 방식을 덮어쓰고 종료 시 복원한다.
//
// 跳躍前の離脱・旋回・再進入を担当し、結果を受けたGAがモンタージュを開始する。
//
//   Exit     : 固定方位で直進。今旋回した場合に照準点を正面に捉える時点の距離（接線距離）が
//              跳躍範囲の中央以上になればTurn
//   Turn     : 最大旋回速度で回転。方向はTurn開始時の方位誤差の符号で決め、
//              照準点が反対側へTurnSideHysteresis以上越えた場合のみ反転
//   Approach : 照準点の方位を追従し、実際の体の向きと距離で跳躍可否を判定
//
// 実行中のみMaxWalkSpeed・MaxAcceleration・回転方式を上書きし、終了時に復元する。
// ==================================================
UCLASS()
class TACTICALAI_API UAbilityTask_LeapRepositionRun : public UAbilityTask
{
	GENERATED_BODY()

public:
	UAbilityTask_LeapRepositionRun(const FObjectInitializer& ObjectInitializer);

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

	// ==================================================
	// 조준점과 선회 판정
	// 照準点と旋回判定
	// ==================================================

	// 타겟 위치를 수평 속도로 LeadTime만큼 앞당긴 조준점. MaxLeadDistance로 제한한다.
	// ターゲット位置を水平速度でLeadTime分先行させた照準点。MaxLeadDistanceで制限する。
	FVector GetAimLocation() const;

	// 현재 헤딩에서 InTurnSign 방향으로 선회할 때 조준점을 정면으로 보는 시점의 캡슐 중심 거리.
	// 조준점이 선회원 안에 있으면 음수를 반환한다.
	// 現在の向きからInTurnSign方向へ旋回した場合に、照準点を正面に捉える時点のカプセル中心間距離。
	// 照準点が旋回円の内側にある場合は負の値を返す。
	double GetTangentAlignDistance(const FVector& AimLocation, double InTurnSign) const;

	TWeakObjectPtr<ACharacter> Runner;
	TWeakObjectPtr<AActor> Target;
	FLeapRepositionRunSettings Settings;
	ERunPhase Phase = ERunPhase::Exit;
	float Elapsed = 0.f;
	double Heading = 0.0;
	double TurnSign = 1.0;
	bool bHasMovementOverride = false;
	float PreviousWalkSpeed = 0.f;
	float PreviousMaxAcceleration = 0.f;
	bool bPreviousOrientToMovement = false;
	bool bPreviousUseControllerYaw = false;
	bool bPreviousUseDesiredRotation = false;
};