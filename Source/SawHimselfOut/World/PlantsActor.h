#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlantsActor.generated.h"

class UInstancedStaticMeshComponent;

/** Many copies of one plant, drawn together. Trees also get a solid trunk each. */
UCLASS()
class SAWHIMSELFOUT_API APlantsActor : public AActor
{
	GENERATED_BODY()

public:
	APlantsActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plants")
	TObjectPtr<UInstancedStaticMeshComponent> Plants;

	/** Never drawn. Stops people, and hides them from Tom. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plants")
	TObjectPtr<UInstancedStaticMeshComponent> Trunks;
};
