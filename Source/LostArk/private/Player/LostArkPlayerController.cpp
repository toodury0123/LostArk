// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/LostArkPlayerController.h"

#include "Blueprint/AIBlueprintHelperLibrary.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"	

#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "GameFramework/SpringArmComponent.h"

#include "Player/LostArkCharacter.h"
#include "Monster/BaseMonster.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Navigation/PathFollowingComponent.h"

ALostArkPlayerController::ALostArkPlayerController()
{
	// ViewPort ¿¡¼­ Mouse È°¼ºÈ­ ÄÚµå
    bShowMouseCursor = true;
    bEnableClickEvents = true;
    bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void ALostArkPlayerController::BeginPlay()
{
    Super::BeginPlay();

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	SetShowMouseCursor(true);

	CurrentMouseCursor = EMouseCursor::Default;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

    if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            Subsystem->AddMappingContext(IMC_LostArk, 0);
        }
    }
	// ì—ë””í„°ì—ì„œ ì •í•œ ì‹œì‘ ëŒ€ê¸° ì‹œê°„ ë™ì•ˆ ì´ë™ê³¼ ìŠ¬ë¼ì´ë”©ì„ ì ê·¼ë‹¤.
	LockMove(StartDelay);
}

void ALostArkPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// ½ºÆäÀÌ½º¹Ù·Î Àü¹æ ½½¶óÀÌµùÀ» ½ÇÇàÇÑ´Ù.
	if (IsValid(InputComponent))
	{
		InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ALostArkPlayerController::OnSlide);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALostArkPlayerController::OnGrenade);
		InputComponent->BindKey(EKeys::Z, IE_Pressed, this, &ALostArkPlayerController::OnPersonalSkill);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
		InputComponent->BindKey(EKeys::X, IE_Pressed, this, &ALostArkPlayerController::OnFillIdentityGauge);
#endif
		InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ALostArkPlayerController::ToggleAutoMove);
	}

	if (UEnhancedInputComponent* EnhancedInput =
		Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->BindAction(ia_RightClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Move);
		EnhancedInput->BindAction(ia_MouseWheel, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Zoom);
		EnhancedInput->BindAction(ia_LeftClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnLeftClick);
		EnhancedInput->BindAction(ia_Bomb, ETriggerEvent::Started, this, &ALostArkPlayerController::OnBomb
		);
	}
}

bool ALostArkPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if ((Params.Event == IE_Pressed || Params.Event == IE_DoubleClick)
		&& Params.Key != EKeys::T && IsAutoMoveActive())
	{
		CancelCurrentMove();
	}

	return Super::InputKey(Params);
}

bool ALostArkPlayerController::IsAutoMoveActive() const
{
	if (!AutoMoveRequestId.IsValid())
	{
		return false;
	}

	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	return IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle
		&& PathFollowing->GetCurrentRequestId() == AutoMoveRequestId;
}

void ALostArkPlayerController::ToggleAutoMove()
{
	if (IsAutoMoveActive())
	{
		CancelCurrentMove();
		return;
	}

	const ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	FVector Destination;
	if (!bCanMove || !IsValid(PlayerCharacter) || PlayerCharacter->IsActionLocked()
		|| PlayerCharacter->IsMovementLocked() || !GetMouseWorldLocation(Destination))
	{
		return;
	}

	// ëˆ„ë¥¸ ìˆœê°„ì˜ ì»¤ì„œ ì§€ì ìœ¼ë¡œ ê²½ë¡œë¥¼ í•œ ë²ˆë§Œ ìš”ì²­í•œë‹¤.
	UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, Destination);
	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	if (IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle)
	{
		AutoMoveRequestId = PathFollowing->GetCurrentRequestId();
	}
}

// ìœ íš¨í•œ ì–‘ìˆ˜ ì‹œê°„ì—ë§Œ íƒ€ì´ë¨¸ë¥¼ ë“±ë¡í•´ 0ì´ˆ ì„¤ì •ì—ì„œë„ ì ê¸ˆì´ ë‚¨ì§€ ì•Šê²Œ í•œë‹¤.
void ALostArkPlayerController::LockMove(float Duration)
{
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	bCanMove = !FMath::IsFinite(Duration) || Duration <= 0.f;
	if (bCanMove) { return; }
	CancelCurrentMove();
	GetWorldTimerManager().SetTimer(MoveLockTimerHandle, this,
		&ALostArkPlayerController::UnlockMove, Duration, false);
}

void ALostArkPlayerController::UnlockMove()
{
	bCanMove = true;
}

void ALostArkPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	Super::EndPlay(EndPlayReason);
}

bool ALostArkPlayerController::GetMouseWorldLocation(FVector& OutLocation)
{
	FHitResult Hit;
	bool bHit = GetHitResultUnderCursor(ECC_Visibility, false, Hit);

	if (!bHit)
	{
		return false;
	}

	OutLocation = Hit.ImpactPoint;
	return true;
}

void ALostArkPlayerController::OnLeftClick(const FInputActionValue& InputValue)
{
	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	// ½ºÅ³ »ç¿ë ÁßÀÌ¸é ÁÂÅ¬¸¯ ÀÔ·Â Â÷´Ü
	if (PlayerCharacter->IsActionLocked() || PlayerCharacter->IsMovementLocked())
	{
		UE_LOG(LogTemp, Error, TEXT("LEFT CLICK BLOCKED BY ACTION LOCK"));
		return;
	}
	
	FHitResult Hit;
	FVector2D CursorPosition;
	if (!GetMousePosition(CursorPosition.X, CursorPosition.Y))
	{
		return;
	}

	// ±ÙÁ¢ÇÑ ¸ó½ºÅÍ¸¦ Á¶ÁØÇÒ ¶§ ÇÃ·¹ÀÌ¾î ÀÚ½ÅÀÌ Á¶ÁØ¼±À» °¡¸®Áö ¾Êµµ·Ï ÇÑ´Ù.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BasicAttackTarget), false, PlayerCharacter);
	if (!GetHitResultAtScreenPosition(CursorPosition, ECC_Visibility, Query, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	FVector Direction =
		Hit.ImpactPoint - PlayerCharacter->GetActorLocation();

	Direction.Z = 0.f;

	if (!Direction.IsNearlyZero())
	{
		PlayerCharacter->SetActorRotation(
			Direction.Rotation()
		);
	}

	Attack(Hit);
}

void ALostArkPlayerController::Attack(const FHitResult& Hit)
{
	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetCharacter());

	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->Attack(Hit);
}

void ALostArkPlayerController::Move(const FInputActionValue& InputValue)
{
	if (!bCanMove || IsAutoMoveActive()) { return; }
	UE_LOG(LogTemp, Error,
		TEXT("MOVE CALLED / VALUE = %f"),
		InputValue.Get<float>());

	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Error,
		TEXT("Move / MovementLock=%d / ActionLock=%d"),
		PlayerCharacter->IsMovementLocked(),
		PlayerCharacter->IsActionLocked()
	);

	if (PlayerCharacter->IsMovementLocked())
	{
		return;
	}

	if (PlayerCharacter->IsActionLocked())
	{
		return;
	}

	const float AxisValue = InputValue.Get<float>();

	if (AxisValue <= 0.f)
	{
		return;
	}

	FHitResult Hit;

	if (!GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	if (MoveClickEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			MoveClickEffect,
			Hit.ImpactPoint
		);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Move To: %s"),
		*Hit.ImpactPoint.ToString()
	);

	UAIBlueprintHelperLibrary::SimpleMoveToLocation(
		this,
		Hit.ImpactPoint
	);
}

void ALostArkPlayerController::Zoom(const FInputActionValue& inputValue)
{
	float AxisValue = inputValue.Get<float>();

	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetCharacter());
	
	if (!PlayerCharacter)
	{
		return;
	}

	if (!PlayerCharacter->GetCameraBoom())
	{
		return;
	}

	float newLength =
		PlayerCharacter->GetCameraBoom()->TargetArmLength
		+ (-AxisValue * 100.f);

	newLength = FMath::Clamp(newLength, 500.f, 1200.f);
	PlayerCharacter->SetCameraArmLength(newLength);
}

void ALostArkPlayerController::OnBomb()
{
	UE_LOG(LogTemp, Error, TEXT("BOMB CALLED"));

	ALostArkCharacter* LostArkCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!LostArkCharacter)
	{
		return;
	}

	// ´Ù¸¥ Çàµ¿ ÁßÀÌ¸é Bomb ÀÔ·Â Â÷´Ü
	if (LostArkCharacter->IsActionLocked())
	{
		UE_LOG(LogTemp, Error, TEXT("MOVE BLOCKED - ACTION LOCK"));
		return;
	}

	// Bomb ÄğÅ¸ÀÓ ÁßÀÌ¸é 1 ÀÔ·Â Â÷´Ü
	if (!LostArkCharacter->CanBomb())
	{
		UE_LOG(LogTemp, Warning, TEXT("BOMB INPUT BLOCKED - COOLDOWN"));
		return;
	}

	FHitResult Hit;

	if (!GetBombHitUnderCursor(Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	LostArkCharacter->BombAttack(Hit);
}

void ALostArkPlayerController::OnGrenade()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		FHitResult Hit;
		if (PlayerCharacter->CanGrenade() && GetBombHitUnderCursor(Hit))
		{
			PlayerCharacter->GrenadeAttack(Hit);
		}
	}
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
void ALostArkPlayerController::OnFillIdentityGauge()
{
	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	if (IsValid(PlayerCharacter) && !PlayerCharacter->IsDead())
	{
		PlayerCharacter->FillIdentityGaugeForTesting();
	}
}
#endif

void ALostArkPlayerController::OnPersonalSkill()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		// ê¸°ì¡´ ë²”ìœ„ ìŠ¤í‚¬ ì¡°ì¤€ì„ ì¬ì‚¬ìš©í•´ ëª¬ìŠ¤í„° ìœ„ì— ì»¤ì„œê°€ ìˆì–´ë„ ì¶©ê²©íŒŒë¥¼ ì§€ë©´ì— ë†“ëŠ”ë‹¤.
		FHitResult Hit;
		if (GetBombHitUnderCursor(Hit) && Hit.bBlockingHit && Hit.ImpactNormal.Z >= 0.5f
			&& !Cast<APawn>(Hit.GetActor()))
		{
			PlayerCharacter->Skill_Character_Personal(Hit.ImpactPoint);
		}
	}
}

void ALostArkPlayerController::CancelCurrentMove()
{
	AutoMoveRequestId = FAIRequestID::InvalidRequest;
	StopMovement();
}

bool ALostArkPlayerController::IsMonster(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	return Actor->ActorHasTag(TEXT("Monster"));
}

// ½ÃÀÛ ½Ã ÀÌµ¿ Àá±İÀ» À¯ÁöÇÏ¸ç ½½¶óÀÌµùÀ» ¿äÃ»ÇÑ´Ù.
void ALostArkPlayerController::OnSlide()
{
	if (!bCanMove) { return; }
	if (ALostArkCharacter* SlidingCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(SlidingCharacter))
	{
		SlidingCharacter->Slide();
	}
}


bool ALostArkPlayerController::GetBombHitUnderCursor(FHitResult& OutHit) const
{
	float MouseX = 0.f, MouseY = 0.f;
	FVector Start, Direction;
	return GetMousePosition(MouseX, MouseY) &&
		DeprojectScreenPositionToWorld(MouseX, MouseY, Start, Direction) &&
		GetBombHitFromRay(Start, Start + Direction * HitResultTraceDistance, OutHit);
}


bool ALostArkPlayerController::GetBombHitFromRay(const FVector& TraceStart, const FVector& TraceEnd, FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) { return false; }
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BombTarget), false, GetPawn());
	const bool bWorldHit = World->LineTraceSingleByChannel(OutHit, TraceStart, TraceEnd, ECC_Visibility, Query);
	float ClosestDistance = bWorldHit ? OutHit.Distance : FVector::Distance(TraceStart, TraceEnd);
	FCollisionObjectQueryParams Pawns;
	Pawns.AddObjectTypesToQuery(ECC_Pawn);
	TArray<FHitResult> PawnHits;
	World->LineTraceMultiByObjectType(PawnHits, TraceStart, TraceEnd, Pawns, Query);
	ABaseMonster* Target = nullptr;
	for (const FHitResult& Hit : PawnHits)
	{
		ABaseMonster* Monster = Cast<ABaseMonster>(Hit.GetActor());
		// ½ÇÁ¦ º® µÚ³ª »ç¸ÁÇÑ ¸ó½ºÅÍ´Â »õ Ç¥ÀûÀ¸·Î ¼±ÅÃÇÏÁö ¾Ê´Â´Ù.
		if (IsValid(Monster) && !Monster->bIsDead && Hit.Distance <= ClosestDistance)
		{
			ClosestDistance = Hit.Distance;
			Target = Monster;
			OutHit = Hit;
		}
	}
	if (!IsValid(Target)) { return bWorldHit; }

	// Ä¿¼­°¡ ¸ó½ºÅÍ µÚ·Î Åë°úÇÏÁö ¾Ê°Ô ÇÏ°í Æø¹ß Áß½ÉÀº Ç¥Àû ¹ß¹Ø ¹Ù´ÚÀ¸·Î ¸ÂÃá´Ù.
	const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
	if (IsValid(Capsule))
	{
		FCollisionQueryParams GroundQuery(Query);
		GroundQuery.AddIgnoredActor(Target);
		const FVector GroundStart = Target->GetActorLocation();
		FHitResult GroundHit;
		if (World->LineTraceSingleByChannel(GroundHit, GroundStart,
			GroundStart - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 100.f), ECC_Visibility, GroundQuery) &&
			GroundHit.ImpactNormal.Z >= 0.5f && !Cast<APawn>(GroundHit.GetActor()))
		{
			OutHit = GroundHit;
		}
	}
	return true;
}
