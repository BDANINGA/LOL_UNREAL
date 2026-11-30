#include "GarenJusticeEffect.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float ImpactTime = .28f;
    constexpr int32 SplinterCount = 14;
    const FName ImpactAge(TEXT("ImpactAge"));
}

AGarenJusticeEffect::AGarenJusticeEffect()
{
    PrimaryActorTick.bCanEverTick = true;
    SetActorEnableCollision(false);
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("StrikeOrigin"));
    Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Greatsword"));
    Seal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImpactSeal"));
    Splinters = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ImpactSplinters"));
    UStaticMeshComponent* Parts[] = {Blade, Seal, Splinters};
    for (UStaticMeshComponent* Part : Parts)
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SwordAsset(TEXT("/Game/VFX/Garen/SM_DemacianJustice"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Impact(TEXT("/Game/VFX/Garen/M_GarenJusticeImpact"));
    Blade->SetStaticMesh(SwordAsset.Object);
    Seal->SetStaticMesh(Plane.Object);
    Seal->SetMaterial(0, Impact.Object);
    Seal->bDisallowNanite = true;
    Seal->SetRelativeLocation(FVector(0., 0., 5.));
    Seal->SetRelativeScale3D(FVector(5.4f, 5.4f, 1.f));
    Splinters->SetStaticMesh(Cone.Object);
    if (SwordAsset.Succeeded()) Splinters->SetMaterial(0, SwordAsset.Object->GetMaterial(0));
}

void AGarenJusticeEffect::SetTarget(ACharacter* InTarget)
{
    Target = InTarget;
}

void AGarenJusticeEffect::BeginPlay()
{
    Super::BeginPlay();
    InitialFootLocation = GetActorLocation();
    if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
    {
        SetActorRotation(FRotator(0.f, Camera->GetCameraRotation().Yaw - 90.f, 0.f));
    }
    BladeMaterial = Blade->CreateDynamicMaterialInstance(0);
    SealMaterial = Seal->CreateDynamicMaterialInstance(0);
    if (auto* ShardMaterial = Splinters->CreateDynamicMaterialInstance(0))
    {
        ShardMaterial->SetScalarParameterValue(TEXT("Splinter"), 1.f);
    }
    for (int32 I = 0; I < SplinterCount; ++I)
    {
        Splinters->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }
    Splinters->SetVisibility(false);
    Animate(0.f);
    SetLifeSpan(ImpactTime + .68f);
}

void AGarenJusticeEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Age < ImpactTime && Target.IsValid())
    {
        // If a kill triggers an immediate respawn/teleport, finish at the original strike.
        const FVector Feet = Target->GetCharacterMovement()->GetActorFeetLocation();
        if (FVector::DistSquared(Feet, InitialFootLocation) < FMath::Square(240.f)) SetActorLocation(Feet);
        else Target.Reset();
    }
    Age += DeltaSeconds;
    Animate(Age);
}

void AGarenJusticeEffect::Animate(float Elapsed)
{
    const float ImpactElapsed = Elapsed - ImpactTime;
    const float Fall = FMath::Clamp((Elapsed - .055f) / (ImpactTime - .055f), 0.f, 1.f);
    const float Height = FMath::Lerp(342.f, -34.f, Fall * Fall * Fall);
    const float Tilt = FMath::Lerp(22.f, 15.f, Fall);
    const FQuat BladeTilt(FVector::YAxisVector, FMath::DegreesToRadians(Tilt));
    Blade->SetRelativeLocationAndRotation(BladeTilt.RotateVector(FVector(0., 0., Height)), BladeTilt);
    if (BladeMaterial) BladeMaterial->SetScalarParameterValue(ImpactAge, ImpactElapsed);
    if (SealMaterial) SealMaterial->SetScalarParameterValue(ImpactAge, ImpactElapsed);

    if (ImpactElapsed < 0.f) return;
    const float Burst = FMath::Clamp(ImpactElapsed / .48f, 0.f, 1.f);
    if (Burst >= 1.f)
    {
        Splinters->SetVisibility(false);
        return;
    }
    Splinters->SetVisibility(true);
    for (int32 I = 0; I < SplinterCount; ++I)
    {
        const float AngleRad = I * 2.399963f;
        const FVector Out(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f);
        const float Reach = 84.f + 21.f * (I % 5);
        const float Peak = 36.f + 18.f * (I % 4);
        const FVector Offset = Out * (16.f + Reach * Burst) + FVector::UpVector * (8.f + Peak * 4.f * Burst * (1.f - Burst));
        const FVector Tangent = Out * Reach + FVector::UpVector * (Peak * 4.f * (1.f - 2.f * Burst));
        const float Fade = 1.f - Burst;
        const FVector Size = FVector(.045f, .045f, .20f + .06f * (I % 3)) * Fade;
        Splinters->UpdateInstanceTransform(I, FTransform(FRotationMatrix::MakeFromZ(Tangent).ToQuat(), Offset, Size), false, I == SplinterCount - 1);
    }
}
