#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TKHUD.generated.h"

struct FTKPopup
{
	FVector WorldPos;
	FString Text;
	FLinearColor Color;
	float Scale = 1.f;
	float Age = 0.f;
	float XJitter = 0.f;
};


/** Immediate-mode juice layer: floating "+N" popups at world positions and full-screen flashes. */
UCLASS()
class ATKHUD : public AHUD
{
	GENERATED_BODY()

public:
	void AddPopup(const FVector& WorldPos, const FString& Text, const FLinearColor& Color, float Scale = 1.f);
	void Flash(const FLinearColor& Color, float Alpha);

	/** Accessibility toggle (flashes); the director reads it for screen shake too. */
	bool bIntenseEffects = true;

	/** Master volume 0..1 from the UI slider. The director applies it to the synth. */
	float SoundVolume = 1.f;

private:
	/** Marker with name and distance; pinned to the screen edge when the target is off screen. */
	void DrawWaypoint(const FVector& Target, const FString& Label, const FLinearColor& Color, class UFont* Font);
	/** Points to the catch field while you are outside it, and home to the safe zone when air runs low. */
	void DrawWaypoints(class UFont* Font);
public:

	virtual void DrawHUD() override;

private:
	static constexpr int32 MaxPopups = 48;
	static constexpr float PopupLife = 1.4f;

	TArray<FTKPopup> Popups;
	FLinearColor FlashColor = FLinearColor::White;
	float FlashAlpha = 0.f;
	float CrossOpen = 0.f;
};
