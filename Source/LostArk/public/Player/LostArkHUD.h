// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ProgressBar.h"

#include "LostArkHUD.generated.h"

class UImage;
class UOverlay;
class UTexture2D;

UCLASS()
class LOSTARK_API ULostArkHUD : public UUserWidget
{
	GENERATED_BODY()

public:
	void Init();
	void UpdateMonsterCount(int32 CurrentMonsterCount);
	void UpdateBombCooldown(float Percent);

	// 2번 슬롯에 남은 쿨다운 비율을 표시한다.
	void UpdateGrenadeCooldown(float Percent);

	// 현재 HP와 MP의 비율을 각 진행바에 전달한다.
	void UpdatePlayerVitals(float HPPercent, float MPPercent);

	// 자원 비율이 바뀔 때만 게이지와 완충 상태를 갱신한다.
	void UpdateIdentityGauge(float Percent);

protected:
	// Slate 위젯이 만들어지기 전에 기존 중앙 Border 아래에 게이지를 연결한다.
	virtual void NativeOnInitialized() override;
	// 2번 스킬 슬롯에 쿨다운 표시를 연결한다.
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	// BP_HUD에서 지정하는 프레임, 해골 및 완충 시 눈의 발광 텍스처다.
	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentityFrameTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentitySkullTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity")
	TObjectPtr<UTexture2D> IdentityEyeGlowTexture;

	UPROPERTY(EditDefaultsOnly, Category = "Identity", meta = (ClampMin = "1"))
	int32 IdentityKeyFontSize = 20;

	// 중앙 슬롯 안에 게이지를 한 번 만들고, 완충 시 해골만 확대한다.
	void ConstructIdentityGauge();
	void UpdateIdentityPulse();
	void StopIdentityPulse();
	TWeakObjectPtr<UProgressBar> IdentityProgressBar;
	TWeakObjectPtr<UOverlay> IdentitySkullOverlay;
	TWeakObjectPtr<UImage> IdentityDefaultSkull;
	TWeakObjectPtr<UOverlay> IdentityGlowingSkull;
	FTimerHandle IdentityPulseTimer;
	double IdentityPulseStart = 0.0;
	bool bIdentityFull = false;

	// 2번 슬롯에 런타임으로 추가한 쿨다운 오버레이를 참조한다.
	TWeakObjectPtr<UProgressBar> GrenadeCooldownBar;

	// BP_HUD 디자이너에 배치된 자원 진행바를 연결한다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> MPBar;

public:
	UPROPERTY(meta = (BindWidget))
	UProgressBar* MonsterCount;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* Skill_1_CoolDownBar;

	UPROPERTY(BlueprintReadOnly, Category = "Chaos")
	int32 TotalMonsterCount = 0;
};
 