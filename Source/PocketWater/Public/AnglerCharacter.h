#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PocketWaterSimCore.h"
#include "AnglerCharacter.generated.h"

class AFlyLineActor;
class ATroutActor;
class UCameraComponent;
class UStaticMeshComponent;
class URiverHydrodynamicsSubsystem;

UCLASS()
class POCKETWATER_API AAnglerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AAnglerCharacter();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UStaticMeshComponent> RodMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TSubclassOf<AFlyLineActor> FlyLineActorClass;

private:
    void MoveForward(float Value);
    void MoveRight(float Value);
    void TurnAtRate(float Value);
    void LookUpAtRate(float Value);

    void CastOrReelPressed();
    void CastOrReelReleased();
    void HookSetPressed();
    void MendUpstreamPressed();
    void MendDownstreamPressed();
    void RetrievePressed();
    void ToggleFlyBox();
    void ToggleCatchLog();

    void SelectFly1();
    void SelectFly2();
    void SelectFly3();
    void SelectFly4();
    void SelectFly5();
    void SelectFly6();
    void SelectFlyIndex(int32 FlyIndex);

    FVector ResolveAimTarget() const;
    void RefreshTroutActors();
    void UpdateStrikeWindow(float DeltaSeconds);
    void UpdateFight(float DeltaSeconds);
    void UpdateMovementSpeedFromWater();
    void PushHudState() const;

    TObjectPtr<AFlyLineActor> FlyLineActor;
    TArray<TObjectPtr<ATroutActor>> TroutActors;
    TWeakObjectPtr<ATroutActor> HookTargetTrout;
    TWeakObjectPtr<URiverHydrodynamicsSubsystem> RiverSubsystem;

    bool bChargingCast = false;
    bool bFightHoldPressure = false;
    int32 FightSteerDirection = 0;
    float ActiveStrikeCountdown = 0.0f;
    bool bHasFight = false;
    float BaseWalkSpeed = 360.0f;
    float WadeWalkSpeed = 220.0f;
    PocketWaterSim::HatchPhase ActiveHatchPhase = PocketWaterSim::HatchPhase::BWOCaddisHatch;
    PocketWaterSim::FightState ActiveFightState;
};
