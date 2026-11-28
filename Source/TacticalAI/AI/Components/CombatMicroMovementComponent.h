#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatMicroMovementComponent.generated.h"

class UTargetSelectorComponent;
class ACharacter;

// =======================================================
// 횡이동 한 번의 실행 상태
// 결과는 다음 횡이동이 시작될 때까지 유지한다.
//
// 一回の横移動の実行状態。
// 結果は次の横移動が開始されるまで保持する。
// =======================================================
UENUM(BlueprintType)
enum class ECombatStrafeState : uint8
{
	Idle,
	Running,
	Completed,
	Interrupted
};

// =======================================================
// 홈 슬롯 주변의 전투 미세 이동
// 홈 슬롯과 대상을 참조하며, MoveTo 진행 중과 공격 동작 중(State_Attacking)에는 이동과 주시를 중단한다.
// 홈 슬롯 반경은 방향 선정 기준이며 이동 범위를 제한하지 않는다.
//
// ホームスロット周辺の戦闘微細移動。
// 外部要求ごとに方向と持続時間を決め、一回移動する。
// ホームスロットと対象を参照し、MoveTo中と攻撃動作中（State_Attacking）は移動と注視を中断する。
// =======================================================
UCLASS(ClassGroup=(TacticalAI), meta=(BlueprintSpawnableComponent))
class TACTICALAI_API UCombatMicroMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatMicroMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// =======================================================
	// 횡이동 실행 요청·취소·결과 조회
	// 한 번에 하나의 요청만 실행한다.
	//
	// 横移動の実行要求・キャンセル・結果取得。
	// 同時に実行する要求は一つに限定する。
	// =======================================================

	// 횡이동을 한 번 시작한다. 실행 중이거나 시작 조건을 만족하지 않으면 false.
	// 一回の横移動を開始する。実行中、または開始条件を満たさない場合はfalse。
	UFUNCTION(BlueprintCallable, Category = "MicroMovement")
	bool StartStrafe();

	// 실행 중인 이동을 중단한다. 종료된 결과와 조건이 유효한 대상 주시는 유지한다.
	// 実行中の移動を中断する。終了済みの結果と、条件が有効な対象注視は維持する。
	UFUNCTION(BlueprintCallable, Category = "MicroMovement")
	void CancelStrafe();

	// 최근 횡이동의 실행 상태.
	// 直近の横移動の実行状態。
	UFUNCTION(BlueprintPure, Category = "MicroMovement")
	ECombatStrafeState GetStrafeState() const { return StrafeState; }

	// 외부 일시 정지. true이면 횡이동과 대상 주시를 즉시 중단한다.
	// 外部からの一時停止。trueなら横移動と対象注視を即座に中断する。
	UFUNCTION(BlueprintCallable, Category = "MicroMovement")
	void SetSuppressed(bool bInSuppressed);

protected:
	// ───── 미세 이동 튜닝 ─────

	// 이동 속도 배율 (캐릭터 최고 속도 대비). 전투 중 위치 조정이므로 낮게.
	// 移動速度倍率（キャラ最高速度比）。戦闘中の位置調整なので低め。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Strafe", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float StrafeSpeedScale = 0.25f;
	
	// 한 번의 이동 지속시간 범위. 외부 취소나 동작 조건 상실 시에는 도중에 중단한다.
	// 一回の移動持続時間の範囲。外部キャンセルや動作条件の喪失時は途中で中断する。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Strafe", meta = (ClampMin = "0.5", Units = "s"))
	FVector2D StrafeDurationRange = FVector2D(2.f, 3.f);
	
	// ───── 홈 슬롯 ─────

	// 홈 슬롯 반경(cm).
	// 이동 시작 시점에 이 반경 안이면 자유 방향, 밖이면 홈 슬롯 방향으로 복귀 이동.
	// ホームスロット半径(cm)。壁ではなく方向規則の基準：内なら自由方向、外なら復帰方向。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Home", meta = (ClampMin = "50.0", Units = "cm"))
	float HomeTolerance = 300.f;

	// ───── 회전 ─────

	// 타겟 방향 회전 보간 속도. 이동 방향과 무관하게 몸은 항상 타겟 쪽을 향한다.
	// ターゲット方向への回転補間速度。移動方向に関係なく体は常にターゲットへ。
	UPROPERTY(EditAnywhere, Category = "MicroMovement", meta = (ClampMin = "0.5"))
	float FaceTargetInterpSpeed = 6.f;

	// ───── 회피 ─────
	// 이 반경 안의 적 쪽으로 향하는 횡이동 방향일수록 선택 확률을 낮춘다(cm). 현재 타겟은 제외.
	// この半径内の敵へ向かう横移動方向ほど選択確率を下げる(cm)。現在のターゲットは除外。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.0", Units = "cm"))
	float EnemyAvoidRadius = 600.f;

	// 적 회피의 강도. 클수록 주변 적에게서 멀어지는 방향을 강하게 우선한다.
	// 敵回避の強さ。大きいほど周辺の敵から離れる方向を強く優先する。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.0"))
	float EnemyAvoidWeight = 2.f;

	// 이 반경 안의 아군(리더 포함) 쪽으로 향하는 방향일수록 선택 확률을 낮춘다(cm).
	// この半径内の味方（リーダー含む）へ向かう方向ほど選択確率を下げる(cm)。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.0", Units = "cm"))
	float AllyAvoidRadius = 300.f;

	// 아군 회피의 강도.
	// 味方回避の強さ。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.0"))
	float AllyAvoidWeight = 1.5f;

	// 아군 위치를 이동 속도로 앞당겨 평가하는 시간(초). 0이면 현재 위치만 사용한다.
	// 味方の位置を移動速度で先読みして評価する時間(秒)。0なら現在位置のみ使用する。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.0", Units = "s"))
	float AllyLookAheadTime = 0.5f;

	// 위험이 큰 방향에도 남기는 최저 가중치. 0이 되지 않아 랜덤성이 유지된다.
	// 危険が大きい方向にも残す最低重み。0にならずランダム性が維持される。
	UPROPERTY(EditAnywhere, Category = "MicroMovement|Avoidance", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float MinDirectionWeight = 0.05f;
	
private:
	// 이번 틱에 미세 이동을 해도 되는 상황인지 순서대로 검사. 하나라도 실패면 아무것도 안 한다.
	// 今ティックに微細移動して良い状況か順に検査。一つでも失敗なら何もしない。
	bool PassesActivationChecks(FVector& OutHomeSlot, const AActor*& OutTarget) const;

	// 이동 방향 결정. 후보 방향을 만들고 주변 적·아군 위험도로 가중 랜덤 선택한다.
	// 移動方向の決定。候補方向を生成し、周辺の敵・味方の危険度で重み付きランダム選択する。
	bool TryPickStrafeDirection(const FVector& HomeSlot, const AActor& Target,
		const FVector& ExcludedDirection, FVector& OutDirection) const;

	// 후보 방향 생성. 반경 밖 = 적 방향~홈 슬롯 방향 사이, 반경 안 = 타겟 거리별 허용 각도대.
	// 候補方向の生成。半径外＝敵方向〜ホームスロット方向の間、半径内＝ターゲット距離別の許容角度帯。
	void BuildCandidateDirections(const FVector& HomeSlot, const AActor& Target,
		TArray<FVector>& OutCandidates) const;

	// 회피 대상 위치 수집. 적은 현재 위치(타겟 제외), 아군은 이동 속도로 앞당긴 위치.
	// 回避対象の位置収集。敵は現在位置（ターゲット除外）、味方は移動速度で先読みした位置。
	void GatherAvoidanceLocations(const AActor& Target,
		TArray<FVector>& OutEnemyLocations, TArray<FVector>& OutAllyLocations) const;

	// 한 방향의 위험도. 가까운 대상 쪽으로 향할수록 크다.
	// 一方向の危険度。近い対象へ向かうほど大きい。
	float CalculateDirectionRisk(const FVector& Origin, const FVector& Direction,
		const TArray<FVector>& EnemyLocations, const TArray<FVector>& AllyLocations) const;

	// 진행도 감시. 입력 방향으로 진행하지 못하면 방향을 재선택하거나 이동을 끝낸다.
	// 進行度の監視。入力方向へ進めない場合は方向を再選択するか、移動を終了する。
	void UpdateBlockedDetection(float DeltaTime, const FVector& HomeSlot, const AActor& Target);
	
	// 이동 입력 제공을 끝내고 결과를 기록한다. 대상 주시는 별도로 관리한다.
	// 移動入力の供給を終了し、結果を記録する。対象注視は別途管理する。
	void FinishStrafe(bool bCompleted);
	
#if ENABLE_DRAW_DEBUG
	// 디버그 표시 (CVar: TacticalAI.DebugMicroMovement). 반경·이동 목표·상태.
	// デバッグ表示。半径・移動目標・状態。
	void DrawDebug(bool bActive, const FVector& HomeSlot) const;
#endif
	
	// 이동 시작/종료 시 회전 방식 전환 (이동 방향 자동 회전 ↔ 타겟 방향 고정).
	// 移動開始/終了時の回転方式切替。
	void BeginCombatFacing();
	void EndCombatFacing();
	
	// 개별 횡이동 실행 상태
	// 종료 결과는 다음 이동이 시작될 때까지 유지한다.
	// 個別の横移動実行状態。
	// 終了結果は次の移動が開始されるまで保持する。
	ECombatStrafeState StrafeState = ECombatStrafeState::Idle;

	bool bCombatFacing = false;
	
	// 외부 일시 정지 상태 (스턴 등 GAS 밖의 정지 요청). 공격 중 정지는 State_Attacking으로 판정한다.
	// 外部からの一時停止状態（スタンなどGAS外の停止要求）。攻撃中の停止はState_Attackingで判定する。
	bool bSuppressed = false;

	// 자유 이동 각도대(도). 적 방향 0도 기준 좌우 크기.
	// 홈 링보다 멀면 접근 성분을 허용하고, 가까우면 옆·바깥쪽만 허용한다.
	// 自由移動の角度帯(度)。敵方向0度基準の左右の大きさ。
	// ホームリングより遠ければ接近成分を許容し、近ければ横・外側のみ許容する。全キャラ共通ルール。
	static constexpr float FreeMoveMinAngleOutsideDeg = 50.f;
	static constexpr float FreeMoveMinAngleOnRingDeg = 80.f;
	static constexpr float FreeMoveMinAngleInsideDeg = 90.f;
	static constexpr float FreeMoveMaxAngleDeg = 120.f;

	// 홈 링(타겟 ~ 홈 슬롯 거리) 판정 허용 오차(cm)와 후보 개수.
	// ホームリング（ターゲット〜ホームスロット距離）判定の許容誤差(cm)と候補数。
	static constexpr float HomeRingTolerance = 50.f;
	static constexpr int32 FreeMoveCandidatesPerSide = 4;
	static constexpr int32 ReturnMoveCandidates = 4;

	// 막힘 판정 규칙. 진행도 = 입력 방향 성분 속도 / 기대 속도.
	// 詰まり判定ルール。進行度＝入力方向成分の速度／期待速度。
	static constexpr float BlockedProgressRatio = 0.5f;
	static constexpr float BlockedDetectTime = 0.15f;
	static constexpr float BlockedDetectGraceTime = 0.2f;
	static constexpr float ExcludedHalfAngleDeg = 45.f;
	static constexpr int32 MaxRedirects = 2;
	
	// 현재 이동 방향(월드 좌표, 이동 시작 시 확정)과 남은 이동 시간.
	// 現在の移動方向（ワールド座標、移動開始時に確定）と残り移動時間。
	FVector StrafeDirection = FVector::ZeroVector;
	float StrafeTimeRemaining = 0.f;
	
	// 현재 방향으로 이동한 시간, 진행 불량 누적 시간, 이번 이동의 재선택 횟수.
	// 現在方向へ移動した時間、進行不良の累積時間、今回の移動の再選択回数。
	float StrafeElapsedTime = 0.f;
	float BlockedTime = 0.f;
	int32 RedirectCount = 0;
	
	// 회전 방식 복원용 원본 값 (이동 시작 시 저장, 종료 시 복원).
	bool bSavedOrientRotationToMovement = true;
};