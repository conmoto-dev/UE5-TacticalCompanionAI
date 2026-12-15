#include "Characters/TacticalCharacterBase.h"
#include "AbilitySystem/CombatHealthComponent.h"
#include "AbilitySystem/Animation/CharacterAnimationSet.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/TacticalAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/TacticalCombatAttributeSet.h"
#include "GameplayEffect.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

ATacticalCharacterBase::ATacticalCharacterBase()
{
	// =======================================================
	// Ability System
	//
	// 동료·적·플레이어 빙의 캐릭터가 공통으로 사용하는 전투 실행 기반.
	// 플레이어와 AI가 바뀌어도 Ability와 전투 상태는 캐릭터에 유지되므로,
	// ASC와 AttributeSet을 Controller가 아닌 캐릭터에 생성한다.
	//
	// 仲間・敵・プレイヤー憑依キャラが共有する戦闘実行基盤。
	// プレイヤーとAIが切り替わってもAbilityと戦闘状態はキャラクターに保持するため、
	// ASCとAttributeSetはControllerではなくキャラクターに生成する。
	// =======================================================
	AbilitySystemComponent =
		CreateDefaultSubobject<UTacticalAbilitySystemComponent>(TEXT("AbilitySystemComponent"));

	CombatAttributeSet =
		CreateDefaultSubobject<UTacticalCombatAttributeSet>(TEXT("CombatAttributeSet"));

	CombatHealthComponent =
		CreateDefaultSubobject<UCombatHealthComponent>(TEXT("CombatHealthComponent"));
	
	// 공통 캡슐 기본값. 
	// 共通カプセル既定値。体格の違う種類は子/BPで上書き。
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// 컨트롤러 회전이 캐릭터를 직접 돌리지 않게 — 캐릭터는 "이동 방향"으로 돈다.
	// コントローラー回転でキャラを直接回さず移動方向に向ける。
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw   = false;
	bUseControllerRotationRoll  = false;

	// 공통 이동 특성 기본값. 종류별 조정(속도 등)은 자식/BP에서.
	// 共通の移動特性。種類別の調整は子/BPで。
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement  = true;
	MoveComp->RotationRate               = FRotator(0.f, 500.f, 0.f);
	MoveComp->JumpZVelocity              = 500.f;
	MoveComp->AirControl                 = 0.35f;
	MoveComp->MaxWalkSpeed               = 500.f;
	MoveComp->MinAnalogWalkSpeed         = 20.f;
	MoveComp->BrakingDecelerationWalking = 2000.f;
	MoveComp->BrakingDecelerationFalling = 1500.f;
}

void ATacticalCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	// 빙의보다 먼저 시작한 경우에 대비해 초기화한다. 이미 끝났으면 건너뛴다.
	// Possessより先に開始した場合に備えて初期化する。完了済みならスキップする。
	InitializeAbilitySystem();
	
	//	초기 HP 적용 후 HP 변경 감시를 시작한다. 
	// 初期HP適用後にHP変更の監視を開始する。
	if (CombatHealthComponent)
	{
		CombatHealthComponent->InitializeWithAbilitySystem(*AbilitySystemComponent);
	}
}

// 부모 처리에서 Controller 변경 알림(NotifyControllerChanged)이 먼저 실행되고,
// 그 뒤 아직 초기화되지 않았으면 여기서 초기화한다.
// 親の処理でController変更通知（NotifyControllerChanged）が先に実行され、
// その後まだ初期化されていなければここで初期化する。
void ATacticalCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitializeAbilitySystem();
}

// =======================================================
// 전투 기반 초기화
//
// Controller의 존재 여부와 관계없이 캐릭터의 ASC를 초기화한다.
// Ability를 소유하는 주체와 실제 수행하는 몸이 모두 이 캐릭터이므로,
// OwnerActor와 AvatarActor에 동일한 Actor를 지정한다.
// PossessedBy와 BeginPlay 중 먼저 호출된 쪽에서 한 번만 실행한다.
//
// 戦闘基盤の初期化。
// Controllerの有無に関係なく、キャラクターのASCを初期化する。
// Abilityの所有主体と実行する身体が同じキャラクターのため、
// OwnerActorとAvatarActorに同じActorを指定する。
// PossessedByとBeginPlayのうち、先に呼ばれた側で一度だけ実行する。
// =======================================================
void ATacticalCharacterBase::InitializeAbilitySystem()
{
	if (bAbilitySystemInitialized || !AbilitySystemComponent) return;

	// [1] 초기화 GE와 Ability가 사용할 소유자·Avatar 정보를 준비한다.
	// [1] 初期化GEとAbilityが使用する所有者・Avatar情報を準備する。
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
	{
		// [2] Ability를 부여하기 전에 캐릭터별 초기 능력치를 적용한다.
		// [2] Abilityを付与する前に、キャラクターごとの初期能力値を適用する。
		if (InitialAttributesEffect)
		{
			const FGameplayEffectSpecHandle InitialSpec =
				AbilitySystemComponent->MakeOutgoingSpec(
					InitialAttributesEffect,
					1.f,
					AbilitySystemComponent->MakeEffectContext());

			if (InitialSpec.IsValid())
			{
				AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(
					*InitialSpec.Data.Get());
			}
		}

		// [3] 초기 능력치 적용 후 시작 Ability를 부여한다.
		// [3] 初期能力値の適用後、初期Abilityを付与する。
		AbilitySystemComponent->GiveStartupAbilities(StartupAbilities);
	}

	bAbilitySystemInitialized = true;
}

// =======================================================
// 조작 주체 변경
//
// 동료 스왑으로 Controller가 바뀌어도 ASC와 Ability는 캐릭터에 남는다.
// ActorInfo가 이전 PlayerController 등의 참조를 유지하지 않도록 갱신한다.
//
// 操作主体の変更。
// 仲間の切替でControllerが変わっても、ASCとAbilityはキャラクターに残る。
// ActorInfoが以前のPlayerControllerなどを参照し続けないよう更新する。
// =======================================================
void ATacticalCharacterBase::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// [1] 최초 빙의 알림은 ASC 초기화 전에 들어올 수 있다(PossessedBy의 부모 처리 중).
	// 그 시점의 초기화는 InitializeAbilitySystem에 맡기고,
	// 여기서는 초기화 이후 Controller가 변경된 경우만 갱신한다.
	//
	// [1] 最初のPossess通知はASC初期化前に届く場合がある（PossessedByの親処理中）。
	// その時点の初期化はInitializeAbilitySystemに任せ、
	// ここでは初期化後にControllerが変更された場合のみ更新する。
	if (!bAbilitySystemInitialized)
	{
		return;
	}
	
	// [2] 같은 캐릭터라도 스왑 후에는 연결된 PlayerController가 달라질 수 있다.
	// ASC가 현재 연결 상태를 사용하도록 ActorInfo의 참조를 다시 조회한다.
	//
	// [2] 同じキャラクターでも、切替後は関連するPlayerControllerが変わる場合がある。
	// ASCが現在の接続状態を参照できるよう、ActorInfo内の参照を再取得する。
	AbilitySystemComponent->RefreshAbilityActorInfo();
}

bool ATacticalCharacterBase::IsDead() const
{
	return AbilitySystemComponent
		&& AbilitySystemComponent->HasMatchingGameplayTag(TacticalGameplayTags::State_Dead);
}

bool ATacticalCharacterBase::IsTargetable_Implementation() const
{
	return AbilitySystemComponent && !IsDead();
}

float ATacticalCharacterBase::GetEncircleRadius_Implementation() const
{
	return EncircleRadius;
}

UAbilitySystemComponent* ATacticalCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

UTacticalAbilitySystemComponent* ATacticalCharacterBase::GetTacticalAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

UAnimMontage* ATacticalCharacterBase::FindAbilityMontage(FGameplayTag AbilityTag) const
{
	// [1] 개별 설정을 우선한다. None은 해당 몽타주의 재생 비활성화를 의미한다.
	// [1] 個別設定を優先する。Noneは該当モンタージュの再生を無効にする指定。
	if (const TObjectPtr<UAnimMontage>* Override = MontageOverrides.Find(AbilityTag))
	{
		return Override->Get();
	}

	// [2] 개별 설정이 없는 경우 공통 몽타주를 조회한다.
	// [2] 個別設定がない場合は共通モンタージュを取得する。
	return DefaultAnimationSet
		? DefaultAnimationSet->FindMontage(AbilityTag)
		: nullptr;
}