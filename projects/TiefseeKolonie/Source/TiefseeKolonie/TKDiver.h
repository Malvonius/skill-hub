#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TKDiver.generated.h"

class UAnimSequenceBase;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UInstancedStaticMeshComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class ATKOceanDirector;
class ATKPlayerController;
struct FInputActionValue;

/**
 * First-person deep-sea diver. Walks the sea floor with heavy, floaty steps, lights the dark with a
 * head lamp and uses whatever the crosshair points at (heart, colony terminals, volcano, wrecks...).
 * Arms are the Blender-made SK_DiverArms (imported by Content/Python/init_unreal.py); without them
 * simple code-animated gloves stand in, so the game always runs.
 */
UCLASS()
class ATKDiver : public ACharacter
{
	GENERATED_BODY()

public:
	ATKDiver();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	/** True while the crosshair rests on something usable. */
	bool HasFocus() const { return Focus.IsValid(); }
	const FString& GetFocusPrompt() const { return FocusPrompt; }
	const FLinearColor& GetFocusColor() const { return FocusColor; }

	static constexpr float UseRange = 1100.f; // cm from the eye

private:
	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartUse();
	void StopUse();
	void StartSprint();
	void StopSprint();
	void ToggleMenu();
	void CycleBuyMode();

	void UpdateFocus();
	void UseFocus();
	void UpdateBodyFeel(float Dt);
	/** Hand net: swings when the crosshair points at nothing usable (cooldown from the Leichter-Stiel gear). */
	void TrySwingNet();
	void UpdateNet(float Dt);
	void PlayArms(UAnimSequenceBase* Anim, bool bLoop);

	ATKOceanDirector* GetDirector();
	ATKPlayerController* GetTKController() const;
	bool IsMenuOpen() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ArmsPivot; // sways and bobs; arms hang from it
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Arms;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GloveL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GloveR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Lamp;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> NetPivot; // the swing rotates this
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> NetPole;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> NetHead;  // grows with the Weiter-Kescher gear
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> NetRim;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> NetBag;

	UPROPERTY() TObjectPtr<UAnimSequenceBase> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> AnimWalk;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> AnimPress;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> AnimSwing;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> CurrentAnim;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> UseAction;
	UPROPERTY() TObjectPtr<UInputAction> SprintAction;
	UPROPERTY() TObjectPtr<UInputAction> MenuAction;
	UPROPERTY() TObjectPtr<UInputAction> BuyModeAction;

	TWeakObjectPtr<ATKOceanDirector> Director;
	TWeakObjectPtr<UPrimitiveComponent> Focus;
	FString FocusPrompt;
	FLinearColor FocusColor = FLinearColor::White;

	bool bUseHeld = false;
	float UseRepeatIn = 0.f;  // seconds until a held use repeats (buying)
	float PressLeft = 0.f;    // seconds left of the press animation
	float SwingT = -1.f;      // 0..1 while the net sweeps, <0 at rest
	float SwingCooldownLeft = 0.f;
	int32 AppliedNetLevel = -1;
	float StepPhase = 0.f;
	FVector2D LookLag = FVector2D::ZeroVector; // arm sway follows the mouse with a delay
};
