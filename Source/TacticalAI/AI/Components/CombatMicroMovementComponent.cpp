#include "AI/Components/CombatMicroMovementComponent.h"
#include "Party/PartyManager.h"
#include "AIController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AI/Interfaces/HomeSlotProvider.h"
#include "AI/Targeting/TargetSelectorComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Characters/PartyCharacter.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "DrawDebugHelpers.h"

// 미세 이동 디버그 표시. 홈 슬롯 반경 / 이동 방향 / 개별 이동 실행 상태.
// 微細移動デバッグ表示。ホームスロット半径／移動方向／個別移動の実行状態。
static TAutoConsoleVariable<bool> CVarDebugMicroMovement(
	TEXT("TacticalAI.DebugMicroMovement"), false,
	TEXT("Show combat micro movement debug: home slot radius, strafe direction, execution state."));

UCombatMicroMovementComponent::UCombatMicroMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatMicroMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// [1] 동작 조건을 잃으면 이동과 주시를 중단한다.
	// [1] 動作条件を失った場合は移動と注視を中断する。
	FVector HomeSlot = FVector::ZeroVector;
	const AActor* Target = nullptr;
	const bool bActive = PassesActivationChecks(HomeSlot, Target);

#if ENABLE_DRAW_DEBUG
	if (CVarDebugMicroMovement.GetValueOnGameThread())
	{
		DrawDebug(bActive, HomeSlot);
	}
#endif

	if (!bActive)
	{
		CancelStrafe();
		EndCombatFacing();
		return;
	}

	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return;

	// [2] 이동 여부와 관계없이 조건을 만족하는 동안 대상을 주시한다.
	// [2] 移動の有無に関わらず、条件を満たす間は対象を注視する。
	if (!bCombatFacing)
	{
		BeginCombatFacing();
	}

	const FVector MyLoc = OwnerCharacter->GetActorLocation();
	const FVector ToTarget = (Target->GetActorLocation() - MyLoc).GetSafeNormal2D();
	if (!ToTarget.IsNearlyZero())
	{
		const FRotator DesiredYaw(0.f, ToTarget.Rotation().Yaw, 0.f);
		const FRotator NewRotation = FMath::RInterpTo(
			OwnerCharacter->GetActorRotation(), DesiredYaw, DeltaTime, FaceTargetInterpSpeed);
		OwnerCharacter->SetActorRotation(NewRotation);
	}

	// [3] 외부에서 요청한 개별 이동만 실행한다.
	// [3] 外部から要求された個別移動のみ実行する。
	if (StrafeState != ECombatStrafeState::Running) return;

	StrafeTimeRemaining -= DeltaTime;
	if (StrafeTimeRemaining <= 0.f)
	{
		FinishStrafe(true);
		return;
	}

	// [4] 입력 방향으로 진행하지 못하면 방향을 바꾸거나 이동을 끝낸다.
	// [4] 入力方向へ進めない場合は方向を変えるか、移動を終了する。
	UpdateBlockedDetection(DeltaTime, HomeSlot, *Target);
	if (StrafeState != ECombatStrafeState::Running) return;

	OwnerCharacter->AddMovementInput(StrafeDirection, StrafeSpeedScale);
}

// =======================================================
// 횡이동 한 번 시작
// 실행 중인 이동은 교체하지 않는다.
// 방향과 지속시간은 요청이 성공할 때 확정한다.
//
// 一回の横移動を開始する。
// 実行中の移動は置き換えない。
// 方向と持続時間は要求成功時に確定する。
// =======================================================
bool UCombatMicroMovementComponent::StartStrafe()
{
	// [1] 중복 요청과 동작 조건을 검사한다.
	// [1] 重複要求と動作条件を検証する。
	if (StrafeState == ECombatStrafeState::Running) return false;

	FVector HomeSlot = FVector::ZeroVector;
	const AActor* Target = nullptr;
	if (!PassesActivationChecks(HomeSlot, Target)) return false;

	// [2] 현재 홈 슬롯과 대상을 기준으로 이동 방향을 선정한다.
	// [2] 現在のホームスロットと対象を基準に移動方向を選択する。
	FVector NewDirection = FVector::ZeroVector;
	if (!TryPickStrafeDirection(HomeSlot, *Target, FVector::ZeroVector, NewDirection)) return false;

	StrafeDirection = NewDirection;
	StrafeTimeRemaining = FMath::FRandRange(
		FMath::Min(StrafeDurationRange.X, StrafeDurationRange.Y),
		FMath::Max(StrafeDurationRange.X, StrafeDurationRange.Y));
	StrafeElapsedTime = 0.f;
	BlockedTime = 0.f;
	RedirectCount = 0;
	StrafeState = ECombatStrafeState::Running;

	return true;
}

void UCombatMicroMovementComponent::CancelStrafe()
{
	if (StrafeState != ECombatStrafeState::Running) return;

	FinishStrafe(false);
}

// =======================================================
// 개별 횡이동 종료
// 이동 입력 제공을 끝내고 결과를 보관한다.
// 주시 조건이 유지되면 이동 종료 후에도 대상을 바라본다.
//
// 個別の横移動を終了する。
// 移動入力の供給を終了し、結果を保持する。
// 注視条件が維持されていれば、移動終了後も対象を向く。
// =======================================================
void UCombatMicroMovementComponent::FinishStrafe(bool bCompleted)
{
	StrafeState = bCompleted
		? ECombatStrafeState::Completed
		: ECombatStrafeState::Interrupted;

	StrafeDirection = FVector::ZeroVector;
	StrafeTimeRemaining = 0.f;
	StrafeElapsedTime = 0.f;
	BlockedTime = 0.f;
	RedirectCount = 0;
}

void UCombatMicroMovementComponent::SetSuppressed(bool bInSuppressed)
{
	bSuppressed = bInSuppressed;

	if (bSuppressed)
	{
		CancelStrafe();
		EndCombatFacing();
	}
}

bool UCombatMicroMovementComponent::PassesActivationChecks(FVector& OutHomeSlot, const AActor*& OutTarget) const
{
	// [1] 외부 일시 정지 (스턴 등 GAS 밖의 정지 요청).
	// [1] 外部からの一時停止（スタンなどGAS外の停止要求）。
	if (bSuppressed) return false;

	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return false;

	// [1-2] 공격 또는 넉백 중에는 Ability의 이동과 방향 제어를 우선하여 횡이동과 주시를 중단한다.
	// [1-2] 攻撃中またはノックバック中はAbilityの移動と向き制御を優先し、横移動と注視を中断する。
	if (const UAbilitySystemComponent* AbilitySystem =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerCharacter))
	{
		if (AbilitySystem->HasMatchingGameplayTag(TacticalGameplayTags::State_Attacking)) return false;
		if (AbilitySystem->HasMatchingGameplayTag(TacticalGameplayTags::State_Knockback)) return false;
	}

	// [2] AI 이동 명령이 없을 것. MoveTo(재배치·추종·트래버설) 진행 중이면 무조건 양보.
	//     이 검사 하나가 이동 명령 충돌의 해결책 전부 — 기존 경로가 항상 이긴다.
	// [2] AI移動命令が無いこと。MoveTo進行中は無条件で譲る。
	const AAIController* AIC = Cast<AAIController>(OwnerCharacter->GetController());
	if (!AIC) return false;
	if (AIC->GetMoveStatus() != EPathFollowingStatus::Idle) return false;

	// [3] 홈 슬롯 존재 (전투 모드 + 커밋 완료 — 판단은 캐릭터의 IHomeSlotProvider 구현부 소관).
	// [3] ホームスロット存在（判断はキャラのIHomeSlotProvider実装側）。
	const IHomeSlotProvider* HomeProvider = Cast<IHomeSlotProvider>(GetOwner());
	if (!HomeProvider) return false;
	if (!HomeProvider->TryGetHomeSlot(OutHomeSlot)) return false;

	// [4] 타겟 존재. 셀렉터는 추상 베이스 타입으로만 조회 — 진영 비의존 유지.
	// [4] ターゲット存在。セレクタは抽象基底型のみで照会。
	const APartyCharacter* PartyChar = Cast<APartyCharacter>(GetOwner());
	if (!PartyChar) return false;

	const UTargetSelectorComponent* Selector = PartyChar->GetTargetSelector();
	if (!Selector) return false;

	OutTarget = Selector->GetCurrentTarget();
	if (!OutTarget) return false;

	return true;
}

// =======================================================
// 횡이동 방향 선택
// 후보 방향마다 주변 적·아군 쪽으로 향하는 정도를 위험도로 환산하고,
// exp(−위험)을 가중치로 랜덤 선택한다. 위험한 방향도 최저 가중치만큼 남긴다.
//
// 横移動方向の選択。
// 候補方向ごとに周辺の敵・味方へ向かう度合いを危険度に換算し、
// exp(−危険度)を重みとしてランダム選択する。危険な方向も最低重み分は残す。
// =======================================================
bool UCombatMicroMovementComponent::TryPickStrafeDirection(const FVector& HomeSlot,
	const AActor& Target, const FVector& ExcludedDirection, FVector& OutDirection) const
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return false;

	// [1] 홈 슬롯과 타겟 기준으로 후보 방향을 만든다.
	// [1] ホームスロットとターゲットを基準に候補方向を生成する。
	TArray<FVector> Candidates;
	BuildCandidateDirections(HomeSlot, Target, Candidates);

	// [2] 막혀서 재선택하는 경우, 막힌 방향 주변 후보를 제외한다.
	// [2] 詰まって再選択する場合、詰まった方向周辺の候補を除外する。
	if (!ExcludedDirection.IsNearlyZero())
	{
		const double ExcludeCos = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(ExcludedHalfAngleDeg)));
		Candidates.RemoveAll([&ExcludedDirection, ExcludeCos](const FVector& Candidate)
		{
			return FVector::DotProduct(Candidate, ExcludedDirection) > ExcludeCos;
		});
	}
	if (Candidates.IsEmpty()) return false;

	// [3] 후보마다 위험도를 가중치로 환산한다.
	// [3] 候補ごとに危険度を重みへ換算する。
	TArray<FVector> EnemyLocations;
	TArray<FVector> AllyLocations;
	GatherAvoidanceLocations(Target, EnemyLocations, AllyLocations);

	const FVector Origin = OwnerCharacter->GetActorLocation();
	TArray<float> Weights;
	Weights.Reserve(Candidates.Num());
	float TotalWeight = 0.f;

	for (const FVector& Candidate : Candidates)
	{
		const float Risk = CalculateDirectionRisk(Origin, Candidate, EnemyLocations, AllyLocations);
		const float Weight = FMath::Max(MinDirectionWeight, FMath::Exp(-Risk));
		Weights.Add(Weight);
		TotalWeight += Weight;
	}

	// [4] 가중 랜덤으로 한 방향을 고른다.
	// [4] 重み付きランダムで一方向を選ぶ。
	float Roll = FMath::FRand() * TotalWeight;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		Roll -= Weights[Index];
		if (Roll <= 0.f)
		{
			OutDirection = Candidates[Index];
			return true;
		}
	}

	OutDirection = Candidates.Last();
	return true;
}

// =======================================================
// 후보 방향 생성
// 구간을 균등 분할하고 각 구간 안에서 무작위 각도를 하나씩 뽑는다.
// 고르게 퍼진 후보를 유지하면서 매번 다른 각도가 나오게 한다.
//
// 候補方向の生成。
// 区間を均等分割し、各区間内でランダムな角度を一つずつ選ぶ。
// 均等に散らばった候補を保ちつつ、毎回異なる角度が出るようにする。
// =======================================================
void UCombatMicroMovementComponent::BuildCandidateDirections(const FVector& HomeSlot,
	const AActor& Target, TArray<FVector>& OutCandidates) const
{
	OutCandidates.Reset();

	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return;

	const FVector MyLoc = OwnerCharacter->GetActorLocation();
	const FVector TargetLoc = Target.GetActorLocation();
	const FVector ToTarget = (TargetLoc - MyLoc).GetSafeNormal2D();
	if (ToTarget.IsNearlyZero()) return;

	// [1] 반경 밖 = 복귀 이동. "적 방향 ~ 홈 슬롯 방향" 사이 각을 분할해 후보를 만든다.
	// [1] 半径外＝復帰移動。「敵方向〜ホームスロット方向」の間の角を分割して候補を生成する。
	if (FVector::Dist2D(MyLoc, HomeSlot) > HomeTolerance)
	{
		const FVector ToHome = (HomeSlot - MyLoc).GetSafeNormal2D();
		if (ToHome.IsNearlyZero()) return;

		const double SignedSectorDeg = FMath::RadiansToDegrees(FMath::Atan2(
			FVector::CrossProduct(ToTarget, ToHome).Z,
			FVector::DotProduct(ToTarget, ToHome)));

		for (int32 Index = 0; Index < ReturnMoveCandidates; ++Index)
		{
			const double Alpha = (Index + FMath::FRand()) / ReturnMoveCandidates;
			OutCandidates.Add(ToTarget.RotateAngleAxis(SignedSectorDeg * Alpha, FVector::UpVector));
		}
		return;
	}

	// [2] 반경 안 = 자유 이동. 타겟 거리를 홈 링(타겟 ~ 홈 슬롯 거리)과 비교해 각도대 하한을 정한다.
	//     링보다 가까우면 옆·바깥쪽만 허용해 타겟 몸통으로 파고들지 않게 한다.
	// [2] 半径内＝自由移動。ターゲット距離をホームリング（ターゲット〜ホームスロット距離）と比較して角度帯の下限を決める。
	//     リングより近ければ横・外側のみ許容し、ターゲットの胴体へ入り込まないようにする。
	const double DistToTarget = FVector::Dist2D(MyLoc, TargetLoc);
	const double HomeRingDist = FVector::Dist2D(HomeSlot, TargetLoc);

	float MinAngleDeg = FreeMoveMinAngleOnRingDeg;
	if (DistToTarget > HomeRingDist + HomeRingTolerance)
	{
		MinAngleDeg = FreeMoveMinAngleOutsideDeg;
	}
	else if (DistToTarget < HomeRingDist - HomeRingTolerance)
	{
		MinAngleDeg = FreeMoveMinAngleInsideDeg;
	}

	// [3] 좌우 각각 각도대를 분할해 후보를 만든다.
	// [3] 左右それぞれ角度帯を分割して候補を生成する。
	const float BandDeg = FreeMoveMaxAngleDeg - MinAngleDeg;
	for (int32 Index = 0; Index < FreeMoveCandidatesPerSide; ++Index)
	{
		const float AngleDeg = MinAngleDeg + BandDeg * (Index + FMath::FRand()) / FreeMoveCandidatesPerSide;
		OutCandidates.Add(ToTarget.RotateAngleAxis(AngleDeg, FVector::UpVector));
		OutCandidates.Add(ToTarget.RotateAngleAxis(-AngleDeg, FVector::UpVector));
	}
}

// =======================================================
// 회피 대상 위치 수집
// 적·아군 목록은 PartyManager에서 조회한다.
//
// 回避対象の位置収集。
// 敵・味方の一覧はPartyManagerから取得する。
// =======================================================
void UCombatMicroMovementComponent::GatherAvoidanceLocations(const AActor& Target,
	TArray<FVector>& OutEnemyLocations, TArray<FVector>& OutAllyLocations) const
{
	OutEnemyLocations.Reset();
	OutAllyLocations.Reset();

	const APartyCharacter* OwnerCharacter = Cast<APartyCharacter>(GetOwner());
	const APartyManager* Manager = OwnerCharacter ? OwnerCharacter->GetPartyManager() : nullptr;
	if (!Manager) return;

	// [1] 인지한 적. 현재 타겟은 허용 각도대가 이미 처리하므로 제외한다.
	// [1] 知覚した敵。現在のターゲットは許容角度帯で処理済みのため除外する。
	for (const AActor* Enemy : Manager->GetPerceivedEnemies())
	{
		if (IsValid(Enemy) && Enemy != &Target)
		{
			OutEnemyLocations.Add(Enemy->GetActorLocation());
		}
	}

	// [2] 아군(리더 포함, 자신·사망자 제외). 이동 중인 아군은 속도로 앞당긴 위치를 사용한다.
	// [2] 味方（リーダー含む、自身・死亡者除外）。移動中の味方は速度で先読みした位置を使う。
	TArray<APartyCharacter*> Allies = Manager->GetFollowers();
	if (APartyCharacter* Leader = Manager->GetLeader())
	{
		Allies.AddUnique(Leader);
	}

	for (const APartyCharacter* Ally : Allies)
	{
		if (!IsValid(Ally) || Ally == OwnerCharacter || Ally->IsDead()) continue;

		OutAllyLocations.Add(Ally->GetActorLocation() + Ally->GetVelocity() * AllyLookAheadTime);
	}
}

// =======================================================
// 방향 위험도
// 대상마다 "그 대상 쪽으로 향하는 정도 × 가까움 × 강도"를 누적한다.
// 반경 밖이거나 진행 방향 뒤쪽에 있는 대상은 0.
//
// 方向の危険度。
// 対象ごとに「その対象へ向かう度合い × 近さ × 強さ」を累積する。
// 半径外、または進行方向の後方にある対象は0。
// =======================================================
float UCombatMicroMovementComponent::CalculateDirectionRisk(const FVector& Origin,
	const FVector& Direction, const TArray<FVector>& EnemyLocations,
	const TArray<FVector>& AllyLocations) const
{
	auto AccumulateRisk = [&Origin, &Direction](
		const TArray<FVector>& Locations, const float Radius, const float Weight) -> float
	{
		if (Radius <= 0.f || Weight <= 0.f) return 0.f;

		float Risk = 0.f;
		for (const FVector& Location : Locations)
		{
			FVector ToSource = Location - Origin;
			ToSource.Z = 0.0;

			const double Distance = ToSource.Size();
			if (Distance <= KINDA_SMALL_NUMBER || Distance >= Radius) continue;

			const double Facing = FMath::Max(0.0, FVector::DotProduct(Direction, ToSource / Distance));
			const double Proximity = 1.0 - Distance / Radius;
			Risk += static_cast<float>(Weight * Facing * Proximity);
		}
		return Risk;
	};

	return AccumulateRisk(EnemyLocations, EnemyAvoidRadius, EnemyAvoidWeight)
		+ AccumulateRisk(AllyLocations, AllyAvoidRadius, AllyAvoidWeight);
}

// =======================================================
// 막힘 감시
// 입력 방향 성분의 속도로 진행도를 판정한다. 벽면을 따라 미끄러지는 경우도 진행도가 떨어져 함께 감지된다.
//
// 詰まりの監視。
// 入力方向成分の速度で進行度を判定する。壁面に沿って滑る場合も進行度が下がり、併せて検知される。
// =======================================================
void UCombatMicroMovementComponent::UpdateBlockedDetection(
	float DeltaTime, const FVector& HomeSlot, const AActor& Target)
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* MoveComp =
		OwnerCharacter ? OwnerCharacter->GetCharacterMovement() : nullptr;
	if (!MoveComp) return;

	// [1] 방향을 정한 직후의 가속 구간은 판정하지 않는다.
	// [1] 方向決定直後の加速区間は判定しない。
	StrafeElapsedTime += DeltaTime;
	if (StrafeElapsedTime < BlockedDetectGraceTime) return;

	// [2] 진행도가 기준 미만인 시간을 누적한다.
	// [2] 進行度が基準未満の時間を累積する。
	const float ExpectedSpeed = MoveComp->GetMaxSpeed() * StrafeSpeedScale;
	if (ExpectedSpeed <= KINDA_SMALL_NUMBER) return;

	const FVector Velocity2D(MoveComp->Velocity.X, MoveComp->Velocity.Y, 0.0);
	const double Progress = FVector::DotProduct(Velocity2D, StrafeDirection) / ExpectedSpeed;

	BlockedTime = Progress < BlockedProgressRatio ? BlockedTime + DeltaTime : 0.f;
	if (BlockedTime < BlockedDetectTime) return;

	// [3] 막힌 방향 주변을 제외하고 재선택한다. 한도를 넘거나 후보가 없으면 이동을 끝낸다.
	// [3] 詰まった方向周辺を除外して再選択する。上限超過、または候補がなければ移動を終了する。
	FVector NewDirection = FVector::ZeroVector;
	if (RedirectCount < MaxRedirects &&
		TryPickStrafeDirection(HomeSlot, Target, StrafeDirection, NewDirection))
	{
		StrafeDirection = NewDirection;
		++RedirectCount;
		StrafeElapsedTime = 0.f;
		BlockedTime = 0.f;
		return;
	}

	FinishStrafe(false);
}

void UCombatMicroMovementComponent::BeginCombatFacing()
{
	// 이동 방향 자동 회전을 끄고 타겟 방향 고정으로. 원본 값 저장 → 종료 시 복원 (캐릭터 전역 설정 존중).
	// 移動方向の自動回転を切りターゲット方向固定へ。原本保存→終了時復元。
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return;

	UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement();
	if (!MoveComp) return;

	bSavedOrientRotationToMovement = MoveComp->bOrientRotationToMovement;
	MoveComp->bOrientRotationToMovement = false;

	bCombatFacing = true;
}

void UCombatMicroMovementComponent::EndCombatFacing()
{
	if (!bCombatFacing) return;

	if (ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			MoveComp->bOrientRotationToMovement = bSavedOrientRotationToMovement;
		}
	}

	bCombatFacing = false;
}

void UCombatMicroMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 실행 중인 이동을 중단하고 회전 설정을 복원한다.
	// 実行中の移動を中断し、回転設定を復元する。
	CancelStrafe();
	EndCombatFacing();

	Super::EndPlay(EndPlayReason);
}

#if ENABLE_DRAW_DEBUG
void UCombatMicroMovementComponent::DrawDebug(bool bActive, const FVector& HomeSlot) const
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return;

	UWorld* World = GetWorld();
	if (!World) return;

	// [1] 홈 슬롯 반경.
	// [1] ホームスロット半径。座標が有効な時のみ描画。
	if (bActive)
	{
		DrawDebugCircle(World, HomeSlot + FVector(0, 0, 5.f), HomeTolerance, 32,
			FColor::White, false, -1.f, 0, 1.5f, FVector::ForwardVector, FVector::RightVector);
		DrawDebugSphere(World, HomeSlot, 12.f, 8, FColor::White, false, -1.f, 0, 1.5f);
	}

	// [2] 이동 중에는 방향을, 그 외에는 최근 개별 이동의 실행 상태를 표시한다.
	// [2] 移動中は方向を、それ以外は直近の個別移動の実行状態を表示する。
	const FVector MyLoc = OwnerCharacter->GetActorLocation();
	if (StrafeState == ECombatStrafeState::Running)
	{
		DrawDebugDirectionalArrow(World, MyLoc,
			MyLoc + StrafeDirection * (100.f + StrafeTimeRemaining * 60.f),
			60.f, FColor::Cyan, false, -1.f, 0, 2.f);
	}
	else if (bActive)
	{
		DrawDebugString(World, MyLoc + FVector(0, 0, 120.f),
			UEnum::GetValueAsString(StrafeState),
			nullptr, FColor::Cyan, 0.f, true);
	}
}
#endif