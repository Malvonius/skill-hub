#include "TKHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

void ATKHUD::AddPopup(const FVector& WorldPos, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (Popups.Num() >= MaxPopups)
	{
		Popups.RemoveAt(0); // oldest goes first; never grows unbounded
	}
	FTKPopup& P = Popups.AddDefaulted_GetRef();
	P.WorldPos = WorldPos;
	P.Text = Text;
	P.Color = Color;
	P.Scale = Scale;
	P.XJitter = FMath::FRandRange(-25.f, 25.f);
}

void ATKHUD::Flash(const FLinearColor& Color, float Alpha)
{
	if (bIntenseEffects)
	{
		FlashColor = Color;
		FlashAlpha = FMath::Max(FlashAlpha, Alpha);
	}
}

void ATKHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;

	if (FlashAlpha > 0.f)
	{
		FLinearColor C = FlashColor;
		C.A = FlashAlpha;
		DrawRect(C, 0.f, 0.f, static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY));
		FlashAlpha = FMath::Max(0.f, FlashAlpha - Dt * 2.5f);
	}

	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	for (int32 i = Popups.Num() - 1; i >= 0; --i)
	{
		FTKPopup& P = Popups[i];
		P.Age += Dt;
		if (P.Age >= PopupLife)
		{
			Popups.RemoveAtSwap(i);
			continue;
		}
		const FVector Screen = Project(P.WorldPos, true);
		if (Screen.Z <= 0.f)
		{
			continue; // behind the camera
		}
		const float T = P.Age / PopupLife;
		// Pop in fast (overshoot), rise, fade in the last 40%.
		const float Pop = T < 0.12f ? FMath::Lerp(0.4f, 1.25f, T / 0.12f) : FMath::Lerp(1.25f, 1.f, FMath::Min(1.f, (T - 0.12f) / 0.15f));
		FLinearColor C = P.Color;
		C.A = T < 0.6f ? 1.f : 1.f - (T - 0.6f) / 0.4f;
		const float Size = 1.6f * P.Scale * Pop;
		const FString& Text = P.Text;
		float W = 0.f, H = 0.f;
		GetTextSize(Text, W, H, Font, Size);
		const float X = Screen.X + P.XJitter * T - W * 0.5f;
		const float Y = Screen.Y - 110.f * T - H * 0.5f;
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, C.A * 0.6f), X + 2.f, Y + 2.f, Font, Size); // shadow
		DrawText(Text, C, X, Y, Font, Size);
	}
}
