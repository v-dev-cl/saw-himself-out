#include "World/PlantsActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

APlantsActor::APlantsActor()
{
	Plants = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Plants"));
	SetRootComponent(Plants);
	Plants->SetMobility(EComponentMobility::Static);
	Plants->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plants->SetCanEverAffectNavigation(false);
	// Leaves are too fine for these, and would only slow the lighting down.
	Plants->bAffectDistanceFieldLighting = false;
	Plants->bAffectDynamicIndirectLighting = false;
	// The wind barely moves them, so their shadows can stay still.
	Plants->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Trunks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Trunks"));
	Trunks->SetupAttachment(Plants);
	Trunks->SetMobility(EComponentMobility::Static);
	Trunks->SetStaticMesh(Cylinder.Object);
	Trunks->SetCollisionProfileName(TEXT("BlockAll"));
	Trunks->SetVisibility(false);
	Trunks->SetCastShadow(false);
	Trunks->bAffectDistanceFieldLighting = false;
}
