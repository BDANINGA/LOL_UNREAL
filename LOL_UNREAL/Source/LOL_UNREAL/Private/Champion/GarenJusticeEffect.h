#pragma once

#include "GameFramework/Actor.h"
#include "GarenJusticeEffect.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// Spawned on rendering peers by Garen's successful R cast.
UCLASS(NotBlueprintable, Transient)
class AGarenJusticeEffect : public AActor
{
    GENERATED_BODY()

public:
    AGarenJusticeEffect();
    void SetTarget(class ACharacter* InTarget);
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void Animate(float Elapsed);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Seal;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Splinters;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BladeMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SealMaterial;
    TWeakObjectPtr<ACharacter> Target;
    FVector InitialFootLocation;
    float Age = 0.f;
};
