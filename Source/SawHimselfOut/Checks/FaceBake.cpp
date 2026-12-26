// Writes down how Epic's face moves in each animation of /Game/Temp/Speech, frame by frame, for Tools/voices/make_talk.py.
// Run in the editor with -EnablePlugins=MetaHumanCharacter. FACE_OUT says where to.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "SkeletalRenderPublic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBakeFacesTest, "SawHimselfOut.Tools.BakeFaces", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBakeFacesTest::RunTest(const FString&)
{
	constexpr float Rate = 30.f;
	const FString Out = FPlatformMisc::GetEnvironmentVariable(TEXT("FACE_OUT"));
	if (Out.IsEmpty())
	{
		AddInfo(TEXT("FACE_OUT is not set, so there is nothing to do"));
		return true;
	}
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Editor) { World = Context.World(); }
	}
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/MetaHumanCharacter/Face/SKM_Face.SKM_Face"));
	if (!TestNotNull(TEXT("A world"), World) || !TestNotNull(TEXT("Epic's face"), Mesh)) { return false; }

	AActor* Actor = World->SpawnActor<AActor>();
	USkeletalMeshComponent* Face = NewObject<USkeletalMeshComponent>(Actor);
	Actor->SetRootComponent(Face);
	Face->SetSkeletalMeshAsset(Mesh);
	Face->SetForcedLOD(1);
	Face->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Face->SetUpdateAnimationInEditor(true);
	// Turns what the speech asks for into muscles that pull.
	UClass* Muscles = LoadClass<UAnimInstance>(nullptr, TEXT("/MetaHumanCharacter/Face/ABP_Face_PostProcess.ABP_Face_PostProcess_C"));
	if (!TestNotNull(TEXT("Epic's face rig"), Muscles)) { return false; }
	Face->SetOverridePostProcessAnimBP(Muscles);
	Face->RegisterComponentWithWorld(World);

	TArray<FFinalSkinVertex> Points;
	double Lowest = 0.0, Highest = 0.0; // How far the jaw turns, in degrees.
	const auto Write = [&](const FString& Name, int32 Frames, TFunctionRef<void(int32)> Pose)
	{
		TArray<uint8> Data;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Pose(Frame);
			Face->TickAnimation(0.f, false);
			Face->RefreshBoneTransforms();
			const double Jaw = Face->GetSocketTransform(TEXT("FACIAL_C_Jaw"), RTS_ParentBoneSpace).Rotator().Roll;
			Lowest = Frame == 0 ? Jaw : FMath::Min(Lowest, Jaw);
			Highest = Frame == 0 ? Jaw : FMath::Max(Highest, Jaw);
			// The points are copied from what was last sent to be drawn.
			Face->MarkRenderDynamicDataDirty();
			Face->DoDeferredRenderUpdates_Concurrent();
			Face->GetCPUSkinnedVertices(Points, 0);
			if (Frame == 0)
			{
				const int32 Head[] = { Points.Num(), Frames };
				Data.Append(reinterpret_cast<const uint8*>(Head), sizeof(Head));
				Data.Reserve(int64(Points.Num()) * Frames * 12 + 8);
			}
			for (const FFinalSkinVertex& Point : Points)
			{
				Data.Append(reinterpret_cast<const uint8*>(&Point.Position), 12);
			}
		}
		FFileHelper::SaveArrayToFile(Data, *(Out / Name + TEXT(".pose")));
		UE_LOG(LogTemp, Display, TEXT("BAKED %s: %d frames of %d points, the jaw turns %.1f degrees"), *Name, Frames, Points.Num(), Highest - Lowest);
	};

	Write(TEXT("_rest"), 1, [&](int32) { Face->SetAnimationMode(EAnimationMode::AnimationSingleNode); });
	TArray<uint8> Uvs;
	for (const FFinalSkinVertex& Point : Points)
	{
		const float Uv[] = { Point.U, Point.V };
		Uvs.Append(reinterpret_cast<const uint8*>(Uv), sizeof(Uv));
	}
	FFileHelper::SaveArrayToFile(Uvs, *(Out / TEXT("_rest.uv")));

	TArray<FAssetData> Found;
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().GetAssetsByPath(TEXT("/Game/Temp/Speech"), Found);
	int32 Lines = 0;
	for (const FAssetData& Asset : Found)
	{
		UAnimSequence* Line = Asset.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName() ? Cast<UAnimSequence>(Asset.GetAsset()) : nullptr;
		if (!Line) { continue; }
		Face->SetAnimation(Line);
		Write(Line->GetName(), FMath::CeilToInt(Line->GetPlayLength() * Rate), [&](int32 Frame) { Face->SetPosition(Frame / Rate, false); });
		// Nobody talks in "idle".
		TestTrue(Line->GetName() + TEXT(" moves the jaw"), Highest - Lowest > (Line->GetName() == TEXT("idle") ? 0.0 : 1.0));
		++Lines;
	}
	Actor->Destroy();
	return TestTrue(TEXT("Some lines"), Lines > 0);
}

#endif
