#include "PocketWaterHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "PocketWaterPlayerController.h"

void APocketWaterHUD::DrawHUD()
{
    Super::DrawHUD();

    APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetOwningPlayerController());
    if (Canvas == nullptr || PC == nullptr)
    {
        return;
    }

    const float ScreenWidth = Canvas->SizeX;
    const float ScreenHeight = Canvas->SizeY;
    const float CenterX = ScreenWidth * 0.5f;
    const float CenterY = ScreenHeight * 0.5f;

    const FLinearColor OrvisGreen = FLinearColor(FColor(0x1C, 0x45, 0x32));
    const FLinearColor WarmStone = FLinearColor(FColor(0xF5, 0xF0, 0xE7));
    const FLinearColor Ink = FLinearColor(FColor(0x23, 0x27, 0x2B));
    const FLinearColor Slate = FLinearColor(FColor(0x5D, 0x63, 0x67));
    const FLinearColor Alert = FLinearColor(FColor(0xE2, 0x8B, 0x42));
    UFont* SmallFont = GEngine != nullptr ? GEngine->GetSmallFont() : nullptr;
    UFont* MediumFont = GEngine != nullptr ? GEngine->GetMediumFont() : nullptr;
    UFont* LargeFont = GEngine != nullptr ? GEngine->GetLargeFont() : nullptr;

    DrawReticle(CenterX, CenterY);

    DrawPill(36.0f, ScreenHeight - 108.0f, 260.0f, 26.0f, WarmStone);
    DrawText(TEXT("Drift Drag"), Ink, 48.0f, ScreenHeight - 104.0f, SmallFont, 0.9f);
    DrawProgressBar(128.0f, ScreenHeight - 100.0f, 152.0f, 14.0f, PC->GetDriftDrag() / 1.2f, OrvisGreen, Slate * 0.25f);

    if (PC->GetStrikeCountdown() > 0.0f)
    {
        const float Pulse = 0.65f + FMath::Sin(GetWorld()->GetTimeSeconds() * 10.0f) * 0.25f;
        DrawPill(CenterX - 170.0f, 72.0f, 340.0f, 44.0f, FLinearColor(Alert.R, Alert.G, Alert.B, Pulse));
        DrawText(
            FString::Printf(TEXT("SET HOOK! [SPACE / CLICK]  %.1fs"), PC->GetStrikeCountdown()),
            FLinearColor::White,
            CenterX - 154.0f,
            82.0f,
            LargeFont,
            0.9f);
    }

    if (PC->HasFightState())
    {
        DrawPill(ScreenWidth - 360.0f, 28.0f, 324.0f, 106.0f, WarmStone);
        DrawText(PC->GetFightPrompt(), OrvisGreen, ScreenWidth - 336.0f, 38.0f, MediumFont, 0.9f);
        DrawText(TEXT("5X Tippet Tension"), Ink, ScreenWidth - 336.0f, 72.0f, SmallFont, 0.85f);
        DrawProgressBar(ScreenWidth - 336.0f, 92.0f, 288.0f, 12.0f, PC->GetTensionNormalized(), Alert, Slate * 0.25f);
        DrawText(TEXT("Fish Stamina"), Ink, ScreenWidth - 336.0f, 108.0f, SmallFont, 0.85f);
        DrawProgressBar(ScreenWidth - 336.0f, 128.0f, 288.0f, 12.0f, PC->GetFishStaminaNormalized(), OrvisGreen, Slate * 0.25f);
    }

    if (PC->IsFlyBoxOpen())
    {
        DrawFlyBox(ScreenWidth, ScreenHeight);
    }

    if (PC->IsCatchLogOpen())
    {
        DrawCatchLog(ScreenWidth, ScreenHeight);
    }
}

void APocketWaterHUD::DrawReticle(const float CenterX, const float CenterY)
{
    const FLinearColor ReticleColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.75f);
    DrawRect(ReticleColor, CenterX - 8.0f, CenterY - 1.0f, 16.0f, 2.0f);
    DrawRect(ReticleColor, CenterX - 1.0f, CenterY - 8.0f, 2.0f, 16.0f);
}

void APocketWaterHUD::DrawPill(const float X, const float Y, const float Width, const float Height, const FLinearColor& FillColor)
{
    DrawRect(FillColor, X, Y, Width, Height);
    DrawLine(X, Y, X + Width, Y, FLinearColor::Black, 1.0f);
    DrawLine(X, Y + Height, X + Width, Y + Height, FLinearColor::Black, 1.0f);
}

void APocketWaterHUD::DrawProgressBar(const float X, const float Y, const float Width, const float Height, const float Alpha, const FLinearColor& FillColor, const FLinearColor& BackgroundColor)
{
    DrawRect(BackgroundColor, X, Y, Width, Height);
    DrawRect(FillColor, X, Y, Width * FMath::Clamp(Alpha, 0.0f, 1.0f), Height);
}

void APocketWaterHUD::DrawFlyBox(const float ScreenWidth, const float ScreenHeight)
{
    APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetOwningPlayerController());
    if (PC == nullptr)
    {
        return;
    }

    static const TCHAR* FlyLabels[6] = {
        TEXT("1 Adams"),
        TEXT("2 Caddis"),
        TEXT("3 BWO"),
        TEXT("4 PT Nymph"),
        TEXT("5 Zebra"),
        TEXT("6 Bugger")
    };

    const FLinearColor OrvisGreen = FLinearColor(FColor(0x1C, 0x45, 0x32));
    const FLinearColor WarmStone = FLinearColor(FColor(0xF5, 0xF0, 0xE7));
    const FLinearColor Ink = FLinearColor(FColor(0x23, 0x27, 0x2B));
    UFont* MediumFont = GEngine != nullptr ? GEngine->GetMediumFont() : nullptr;
    UFont* SmallFont = GEngine != nullptr ? GEngine->GetSmallFont() : nullptr;

    DrawPill(ScreenWidth * 0.5f - 230.0f, ScreenHeight - 250.0f, 460.0f, 176.0f, WarmStone);
    DrawText(TEXT("Fly Box"), OrvisGreen, ScreenWidth * 0.5f - 206.0f, ScreenHeight - 232.0f, MediumFont, 0.95f);

    for (int32 Index = 0; Index < 6; ++Index)
    {
        const float RowX = ScreenWidth * 0.5f - 206.0f + (Index % 2) * 212.0f;
        const float RowY = ScreenHeight - 194.0f + (Index / 2) * 38.0f;
        const bool bSelected = PC->GetSelectedFlyIndex() == Index;
        DrawPill(RowX, RowY, 184.0f, 28.0f, bSelected ? OrvisGreen : FLinearColor::White);
        DrawText(FlyLabels[Index], bSelected ? FLinearColor::White : Ink, RowX + 10.0f, RowY + 6.0f, SmallFont, 0.85f);
    }
}

void APocketWaterHUD::DrawCatchLog(const float ScreenWidth, const float ScreenHeight)
{
    APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetOwningPlayerController());
    if (PC == nullptr)
    {
        return;
    }

    const FLinearColor OrvisGreen = FLinearColor(FColor(0x1C, 0x45, 0x32));
    const FLinearColor WarmStone = FLinearColor(FColor(0xF5, 0xF0, 0xE7));
    const FLinearColor Ink = FLinearColor(FColor(0x23, 0x27, 0x2B));
    UFont* MediumFont = GEngine != nullptr ? GEngine->GetMediumFont() : nullptr;
    UFont* SmallFont = GEngine != nullptr ? GEngine->GetSmallFont() : nullptr;

    DrawPill(ScreenWidth - 420.0f, ScreenHeight - 300.0f, 380.0f, 240.0f, WarmStone);
    DrawText(TEXT("Catch Log"), OrvisGreen, ScreenWidth - 396.0f, ScreenHeight - 280.0f, MediumFont, 0.95f);

    const TArray<FCatchRecord>& CatchLog = PC->GetCatchLog();
    if (CatchLog.Num() == 0)
    {
        DrawText(TEXT("No fish to hand yet."), Ink, ScreenWidth - 396.0f, ScreenHeight - 236.0f, SmallFont, 0.85f);
        return;
    }

    for (int32 Index = 0; Index < CatchLog.Num() && Index < 5; ++Index)
    {
        const FCatchRecord& Catch = CatchLog[Index];
        const float RowY = ScreenHeight - 236.0f + Index * 32.0f;
        const FString RowText = FString::Printf(TEXT("%s  %.1f\"  %s"), *Catch.SpeciesLabel, Catch.LengthInches, *Catch.PocketName.ToString());
        DrawText(RowText, Ink, ScreenWidth - 396.0f, RowY, SmallFont, 0.82f);
    }
}
