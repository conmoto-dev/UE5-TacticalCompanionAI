#include "AbilitySystem/Abilities/LeapAttackAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/TacticalCombatAttributeSet.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/Targeting/TargetSelectorComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "MotionWarpingComponent.h"
#include "TacticalAI.h"


UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Event_Attack_Leap_Takeoff, "Event.Attack.Leap.Takeoff");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Event_Attack_Leap_ContactEnd, "Event.Attack.Leap.ContactEnd");

namespace
{
	const FName LeapLandingName(TEXT("LeapLanding"));
}

ULeapAttackAbility::ULeapAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(TacticalGameplayTags::Ability_Attack_Leap);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(TacticalGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Dead);
}

bool ULeapAttackAbility::TryGetEngageDistance(
	const FGameplayAbilityActorInfo& ActorInfo, float& OutDistance) const
{
	OutDistance = RunSettings.MaxLeapDistance;
	return OutDistance > RunSettings.MinLeapDistance;
}

// ==================================================
// 타겟을 한 번 선택하고, 선회 Task와 몽타주가 같은 타겟을 사용한다.
// ターゲットを一度選び、旋回Taskとモンタージュで同じ対象を使う。
// ==================================================
void ULeapAttackAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ACharacter* Runner = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	RunCharacter = Runner;
	MotionWarping = Runner ? Runner->FindComponentByClass<UMotionWarpingComponent>() : nullptr;
	TargetSelector = Runner ? Runner->FindComponentByClass<UTargetSelectorComponent>() : nullptr;
	RunTarget = TargetSelector.IsValid() ? TargetSelector->GetCurrentTarget() : nullptr;
	bTookOff = false;
	if (!RunTarget.IsValid() || !TargetSelector->IsValidCandidate(RunTarget.Get())
		|| !MotionWarping.IsValid() || !LeapMontage || !DamageEffectClass)
	{
		HandleCancelled();
		return;
	}

	if (!LeapMontage->HasRootMotion())
	{
		UE_LOG(LogTacticalAI, Warning, TEXT("跳躍モンタージュのルートモーションを確認してください。Montage=%s"), *GetNameSafe(LeapMontage));
		HandleCancelled();
		return;
	}

	// [1] 이미 정렬된 경우에도 동기 완료 알림을 받도록 시작 전에 바인딩한다.
	// [1] 既に整列している場合の同期完了も受け取れるよう、開始前にバインドする。
	UAbilityTask_LeapRepositionRun* Run = UAbilityTask_LeapRepositionRun::CreateLeapRepositionRun(
		this, RunTarget.Get(), RunSettings);
	Run->OnRunFinished.BindUObject(this, &ULeapAttackAbility::HandleRunFinished);
	Run->ReadyForActivation();
}

// ==================================================
// 준비가 끝나면 몽타주와 이륙·접촉 종료 이벤트 대기를 시작한다.
// 準備完了後、モンタージュと離陸・接触終了イベントの待機を開始する。
// ==================================================
void ULeapAttackAbility::HandleRunFinished(bool bReadyToLeap)
{
	if (!IsActive()) return;
	ACharacter* Runner = RunCharacter.Get();
	AActor* Target = RunTarget.Get();
	if (!bReadyToLeap || !Runner || !Target || !TargetSelector.IsValid()
		|| !TargetSelector->IsValidCandidate(Target))
	{
		HandleCancelled();
		return;
	}

	// [1] 질주 성공 시 공격 비용·쿨다운을 확정한다. 조준은 이륙 직전에 결정한다.
	// [1] 走行成功時にコストとクールダウンを確定し、照準は離陸直前に決める。
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		HandleCancelled();
		return;
	}
	if (!IsActive()) return;
	Runner->GetCharacterMovement()->StopMovementImmediately();

	// [2] 첫 프레임의 Notify도 받을 수 있도록 이벤트 대기를 먼저 활성화한다.
	// [2] 先頭フレームのNotifyも受け取れるよう、先にイベント待機を有効にする。
	UAbilityTask_WaitGameplayEvent* Takeoff = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, TAG_Event_Attack_Leap_Takeoff, nullptr, true, true);
	UAbilityTask_WaitGameplayEvent* ContactEnd = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, TAG_Event_Attack_Leap_ContactEnd, nullptr, true, true);
	UAbilityTask_PlayMontageAndWait* Montage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, LeapMontage, 1.f, NAME_None, true, 1.f, 0.f, true);
	Takeoff->EventReceived.AddDynamic(this, &ULeapAttackAbility::HandleTakeoff);
	ContactEnd->EventReceived.AddDynamic(this, &ULeapAttackAbility::HandleContactEnd);
	Montage->OnBlendOut.AddDynamic(this, &ULeapAttackAbility::CloseContact);
	Montage->OnCompleted.AddDynamic(this, &ULeapAttackAbility::HandleCompleted);
	Montage->OnInterrupted.AddDynamic(this, &ULeapAttackAbility::HandleCancelled);
	Montage->OnCancelled.AddDynamic(this, &ULeapAttackAbility::HandleCancelled);
	Takeoff->ReadyForActivation();
	ContactEnd->ReadyForActivation();
	Montage->ReadyForActivation();
}

// ==================================================
// 타겟과의 거리에 관계없이 사용할 수평 도약 거리. 시작 자세·착지 후 모션은 제외한다.
// 対象との距離に依存しない水平跳躍距離。予備動作と着地後の動作は含まない。
// ==================================================
float ULeapAttackAbility::GetLeapDistance(ACharacter& Runner) const
{
	TArray<FMotionWarpingWindowData> Windows;
	UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(LeapMontage, LeapLandingName, Windows);
	if (Windows.Num() != 1)
	{
		UE_LOG(LogTacticalAI, Warning, TEXT("跳躍モンタージュにはLeapLanding区間を1つ設定してください。Montage=%s"), *GetNameSafe(LeapMontage));
		return 0.f;
	}
	if (LeapDistanceOverride > 0.f) return LeapDistanceOverride;

	const FMotionWarpingWindowData& Window = Windows[0];
	const FTransform LocalMotion = UMotionWarpingUtilities::ExtractRootMotionFromAnimation(LeapMontage, Window.StartTime, Window.EndTime);
	return Runner.GetMesh()->ConvertLocalRootMotionToWorld(LocalMotion).GetTranslation().Size2D()
		* Runner.GetAnimRootMotionTranslationScale();
}

// ==================================================
// 이륙 순간에 방향과 비거리를 확정한다. 대상이 가까워도 그 앞에서 멈추지 않는다.
// 離陸時に方向と飛距離を確定する。近距離でも対象の手前では止まらない。
// ==================================================
void ULeapAttackAbility::HandleTakeoff(FGameplayEventData Payload)
{
	if (!IsActive() || bTookOff) return;
	ACharacter* Runner = RunCharacter.Get();
	AActor* Target = RunTarget.Get();
	UMotionWarpingComponent* Warping = MotionWarping.Get();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!Runner || !Target || !Warping || !ASC || !TargetSelector.IsValid()
		|| !TargetSelector->IsValidCandidate(Target) || !Runner->GetCharacterMovement()->IsMovingOnGround())
	{
		HandleCancelled();
		return;
	}

	// [1] 타겟이 파고들거나 옆으로 빠져도 발동 후 급회전·과도한 거리 보정을 막는다.
	// [1] 対象が接近・横移動しても、踏み切り後の急旋回や過度な距離補正を防ぐ。
	UCharacterMovementComponent* Movement = Runner->GetCharacterMovement();
	const FVector ToTarget = Target->GetActorLocation() - Runner->GetActorLocation();
	const double FacingYaw = Runner->GetActorRotation().Yaw;
	const double AimDelta = ToTarget.SizeSquared2D() > UE_SMALL_NUMBER
		? FMath::FindDeltaAngleDegrees(FacingYaw, ToTarget.Rotation().Yaw) : 0.0;
	const double MaxAngle = RunSettings.AlignAngle;
	const FRotator Aim(0.0, FacingYaw + FMath::Clamp(AimDelta, -MaxAngle, MaxAngle), 0.0);
	const float Distance = GetLeapDistance(*Runner);
	if (Distance <= UE_KINDA_SMALL_NUMBER)
	{
		HandleCancelled();
		return;
	}
	LeapDirection = Aim.Vector();
	const FVector Landing = Movement->GetActorFeetLocation() + LeapDirection * Distance;
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(LeapLandingName, Landing, Aim);

	// [2] 이륙 시 공격력을 확정하고, 캡슐이 몽타주의 수직 루트 이동을 따르게 한다.
	// [2] 離陸時の攻撃力を確定し、モンタージュの上下のルート移動をカプセルに反映する。
	const float Damage = ASC->GetNumericAttribute(UTacticalCombatAttributeSet::GetBasicAttackPowerAttribute()) * DamageMultiplier;
	if (Damage > 0.f)
	{
		ContactDamageSpec = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
		if (ContactDamageSpec.IsValid())
		{
			ContactDamageSpec.Data->SetSetByCallerMagnitude(TacticalGameplayTags::Data_Damage, Damage);
		}
	}
	bTookOff = true;
	bContactOpen = true;
	PreviousContactCenter = GetContactCenter(*Runner);
	Runner->OnCharacterMovementUpdated.AddDynamic(this, &ULeapAttackAbility::HandleMovementUpdated);
	// [3] 몸통 판정 동안 Pawn만 통과한다. 월드 충돌 채널은 계속 지형 이동을 제한한다.
	// [3] 胴体判定中はPawnだけを通過する。地形に対する衝突応答は維持する。
	UCapsuleComponent* Capsule = Runner->GetCapsuleComponent();
	PreviousPawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
	if (PreviousPawnResponse == ECR_Block) Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	if (!bContactOpen) return;
	Movement->SetMovementMode(MOVE_Flying);
	SampleContact();
}

FVector ULeapAttackAbility::GetContactCenter(const ACharacter& Runner) const
{
	return Runner.GetActorTransform().TransformPositionNoScale(ContactOffset);
}

void ULeapAttackAbility::HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity)
{
	SampleContact();
}

// ==================================================
// 직전 몸통 중심에서 현재 중심까지 구가 지나간 공간을 캡슐 하나로 조회한다.
// 前回から現在の胴体中心まで、球が通過した領域をカプセル1個で照会する。
// ==================================================
void ULeapAttackAbility::SampleContact()
{
	ACharacter* Runner = RunCharacter.Get();
	UTargetSelectorComponent* Selector = TargetSelector.Get();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!bContactOpen || !Runner || !Selector || !SourceASC || !ContactDamageSpec.IsValid()) return;

	// [1] 이동 거리가 0이면 현재 위치의 구가 된다. 이륙 순간에 겹친 대상도 포함한다.
	// [1] 移動距離が0なら現在位置の球になる。離陸時点で重なっている対象も含む。
	const FVector Start = PreviousContactCenter;
	const FVector End = GetContactCenter(*Runner);
	PreviousContactCenter = End;
	const FVector Segment = End - Start;
	const double Length = Segment.Size();
	const float Radius = ContactRadius > 0.f ? ContactRadius : Runner->GetSimpleCollisionRadius();
	const bool bMoved = Length > UE_KINDA_SMALL_NUMBER;
	const FQuat Rotation = bMoved ? FQuat::FindBetweenNormals(FVector::UpVector, Segment / Length) : FQuat::Identity;
	const FCollisionShape Shape = bMoved ? FCollisionShape::MakeCapsule(Radius, Radius + 0.5f * Length)
		: FCollisionShape::MakeSphere(Radius);
	TArray<FOverlapResult> Overlaps;
	Runner->GetWorld()->OverlapMultiByObjectType(Overlaps, (Start + End) * 0.5, Rotation,
		FCollisionObjectQueryParams(ECC_Pawn), Shape, FCollisionQueryParams(SCENE_QUERY_STAT(LeapContact), false, Runner));

	// [2] 적용 전에 대상을 기록한다. 복수 컴포넌트, 재접촉, GE 콜백 재진입에 의한 중복을 막는다.
	// [2] 適用前に対象を記録し、複数部位・再接触・GEコールバックの再入による重複を防ぐ。
	const FGameplayEffectSpecHandle DamageSpec = ContactDamageSpec;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (!bContactOpen) break;
		AActor* Candidate = Overlap.GetActor();
		if (!IsValid(Candidate) || HitActors.Contains(Candidate) || !Selector->IsValidCandidate(Candidate)) continue;
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Candidate))
		{
			HitActors.Add(Candidate);
			// 중앙 접촉은 전방, 측면 접촉은 닿은 쪽 바깥 방향을 함께 전달한다.
			// 中央は前方、側面は接触した側の外向き成分も加えて通知する。
			const FVector CenterAtContact = bMoved ? FMath::ClosestPointOnSegment(Candidate->GetActorLocation(), Start, End) : End;
			const FVector Right = FVector::CrossProduct(FVector::UpVector, LeapDirection);
			const double Side = FMath::Clamp(FVector::DotProduct(Candidate->GetActorLocation() - CenterAtContact, Right)
				/ FMath::Max<double>(Radius + Candidate->GetSimpleCollisionRadius(), 1.0), -1.0, 1.0);
			const FVector PushDirection = (LeapDirection + Side * Right).GetSafeNormal2D();

			FGameplayEventData Reaction;
			Reaction.EventTag = TacticalGameplayTags::Event_Hit_Knockback;
			Reaction.Instigator = Runner;
			Reaction.Target = Candidate;
			auto* Contact = new FGameplayAbilityTargetData_LocationInfo();
			Contact->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
			Contact->TargetLocation.LiteralTransform = FTransform(PushDirection.Rotation(), Candidate->GetActorLocation());
			Reaction.TargetData.Add(Contact);
			SourceASC->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data.Get(), TargetASC);
			if (IsValid(TargetASC) && IsValid(Candidate) && !TargetASC->HasMatchingGameplayTag(TacticalGameplayTags::State_Dead))
			{
				TargetASC->HandleGameplayEvent(TacticalGameplayTags::Event_Hit_Knockback, &Reaction);
			}
		}
	}
}

// ==================================================
// 정상적인 접촉 종료에서만 마지막 구간을 검사하고, 공중에 남으면 낙하로 전환한다.
// 通常の接触終了時のみ最後の区間を判定し、空中に残った場合は落下に移る。
// ==================================================
void ULeapAttackAbility::HandleContactEnd(FGameplayEventData Payload)
{
	if (!bContactOpen) return;
	SampleContact();
	CloseContact();
}

void ULeapAttackAbility::CloseContact()
{
	if (!bContactOpen) return;
	bContactOpen = false;
	if (ACharacter* Runner = RunCharacter.Get())
	{
		Runner->OnCharacterMovementUpdated.RemoveDynamic(this, &ULeapAttackAbility::HandleMovementUpdated);
		UCapsuleComponent* Capsule = Runner->GetCapsuleComponent();
		if (PreviousPawnResponse == ECR_Block && Capsule->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap)
		{
			Capsule->SetCollisionResponseToChannel(ECC_Pawn, PreviousPawnResponse);
		}
		UCharacterMovementComponent* Movement = Runner->GetCharacterMovement();
		if (Movement && Movement->MovementMode == MOVE_Flying)
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void ULeapAttackAbility::HandleCompleted()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, !bTookOff);
}

void ULeapAttackAbility::HandleCancelled()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void ULeapAttackAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	CloseContact();
	if (bTookOff && MotionWarping.IsValid()) MotionWarping->RemoveWarpTarget(LeapLandingName);
	bTookOff = false;
	HitActors.Reset();
	ContactDamageSpec = FGameplayEffectSpecHandle();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}