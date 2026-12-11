#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PocketWaterHUD.generated.h"

UCLASS()
class POCKETWATER_API APocketWaterHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void DrawReticle(float CenterX, float CenterY);
    void DrawPill(float X, float Y, float Width, float Height, const FLinearColor& FillColor);
    void DrawProgressBar(float X, float Y, float Width, float Height, float Alpha, const FLinearColor& FillColor, const FLinearColor& BackgroundColor);
    void DrawFlyBox(float ScreenWidth, float ScreenHeight);
    void DrawCatchLog(float ScreenWidth, float ScreenHeight);
};
