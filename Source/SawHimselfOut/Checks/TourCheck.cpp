#include "Checks/NightScript.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Night/NightDirector.h"
#include "Night/RescueScene.h"
#include "Player/EllenCharacter.h"
#include "Tests/AutomationCommon.h"
#include "World/PoliceCarActor.h"
#include "World/ReceiverActor.h"

namespace TourCheck
{
	struct FStop
	{
		const TCHAR* Name;
		/** Plan position in metres, as in Tools/house_layout.py. */
		double X, Y;
		float Yaw, Pitch;
		bool bFlashlight;
	};

	const FStop Stops[] = {
		{TEXT("living"), 4.7, 4.4, 235.f, -14.f, false},
		{TEXT("kitchen"), 4.6, 5.4, -45.f, -12.f, false},
		{TEXT("hall"), 5.75, 1.2, 0.f, 0.f, true},
		{TEXT("dad"), 7.2, 3.5, 120.f, -14.f, true},
		{TEXT("tv"), 3.1, 1.9, 90.f, -22.f, false},
		{TEXT("porch"), 5.6, -1.2, 180.f, 0.f, false},
		{TEXT("woods"), 5.2, -12.5, 215.f, 0.f, true},
		{TEXT("house"), 3.0, -10.0, 20.f, 2.f, true}};

	APlayerController* Player()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && Context.World() && Context.World()->HasBegunPlay())
			{
				return Context.World()->GetFirstPlayerController();
			}
		}
		return nullptr;
	}
}

using namespace TourCheck;

/** Visits each place, measures the speed there and saves a picture to Saved/Tour. For exported games, where the Python tools don't exist. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTour, "SawHimselfOut.Tour.Pictures", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTour::RunTest(const FString&)
{
	IConsoleManager::Get().FindConsoleVariable(TEXT("sho.Start"))->Set(3, ECVF_SetByConsole);
	AutomationOpenMap(TEXT("/Game/Maps/House"), /*bForceReload=*/true);
	AddCommand(new FWaitLatentCommand(4.f));
	AddCommand(new FFunctionLatentCommand([]
	{
		for (TActorIterator<ANightDirector> It(Player()->GetWorld()); It; ++It)
		{
			It->EveningSeconds = 9999.f;
		}
		for (TActorIterator<AReceiverActor> It(Player()->GetWorld()); It; ++It)
		{
			It->SetOn(true);
		}
		Player()->ConsoleCommand(TEXT("r.VSync 0"));
		Player()->ConsoleCommand(TEXT("t.MaxFPS 0"));
		return true;
	}));

	for (const FStop& Stop : Stops)
	{
		AddCommand(new FFunctionLatentCommand([Stop]
		{
			AEllenCharacter* Ellen = CastChecked<AEllenCharacter>(Player()->GetPawn());
			Ellen->SetActorLocation(FVector(Stop.Y * 100.0, Stop.X * 100.0, 92.0), false, nullptr, ETeleportType::TeleportPhysics);
			Player()->SetControlRotation(FRotator(Stop.Pitch, Stop.Yaw, 0.f));
			Ellen->SetFlashlight(Stop.bFlashlight);
			return true;
		}));
		AddCommand(new FWaitLatentCommand(2.2f));
		const TSharedRef<TArray<double>> Frames = MakeShared<TArray<double>>();
		AddCommand(new FFunctionLatentCommand([Frames]
		{
			Frames->Add(FPlatformTime::Seconds());
			return Frames->Last() - (*Frames)[0] > 2.0;
		}));
		AddCommand(new FFunctionLatentCommand([this, Stop, Frames]
		{
			double Slowest = 0.0;
			for (int32 Index = 1; Index < Frames->Num(); ++Index)
			{
				Slowest = FMath::Max(Slowest, (*Frames)[Index] - (*Frames)[Index - 1]);
			}
			int32 Width = 0, Height = 0;
			Player()->GetViewportSize(Width, Height);
			UE_LOG(LogTemp, Display, TEXT("TOUR %s: %.0f fps at %dx%d, slowest frame %.0f ms"), Stop.Name, (Frames->Num() - 1) / (Frames->Last() - (*Frames)[0]), Width, Height, Slowest * 1000.0);
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour") / Stop.Name) + TEXT(".png");
			Player()->ConsoleCommand(FString::Printf(TEXT("HighResShot 1280x720 filename=\"%s\""), *File));
			return true;
		}));
		AddCommand(new FWaitLatentCommand(0.8f));
	}
	return true;
}

/** The same for the police, whose flashing lights are the most work the game ever has, and for the title screen. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPoliceTour, "SawHimselfOut.Tour.Police", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPoliceTour::RunTest(const FString&)
{
	NightTests::FScript Script(*this);
	Script.Do([]
	{
		Player()->ConsoleCommand(TEXT("r.VSync 0"));
		Player()->ConsoleCommand(TEXT("t.MaxFPS 0"));
		NightTests::PlaceEllen(8.0, -4.4);
		NightTests::Find<ANightDirector>()->HuntSeconds = 2.f;
	});
	Script.StartHunt();
	Script.Do([] { NightTests::Find<AVisitorCharacter>()->SearchSpeed = 0.f; });
	const TSharedRef<TArray<double>> Frames = MakeShared<TArray<double>>();
	const TSharedRef<double> From = MakeShared<double>(0.0);
	Script.Until(TEXT("the police come"), 20.0, [] { return NightTests::Find<APoliceCarActor>() != nullptr; });
	Script.Until(TEXT("they find her"), 45.0, [Frames, From]
	{
		const double Now = FPlatformTime::Seconds();
		NightTests::LookAt(NightTests::Find<APoliceCarActor>()->GetActorLocation() + FVector(0.0, 0.0, 70.0));
		Frames->Add(Now);
		// A picture every other second. Taking one is slow, so those frames don't count.
		if (Now - *From > 2.0)
		{
			static int32 Number = 0;
			*From = Now;
			Player()->ConsoleCommand(FString::Printf(TEXT("HighResShot 1280x720 filename=\"%sTour/police%02d.png\""), *FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Number++));
			Frames->Add(-1.0);
		}
		return NightTests::Find<ARescueScene>()->HasFoundHer();
	});
	Script.Do([Frames]
	{
		TArray<double> Times;
		for (int32 i = 1; i < Frames->Num(); ++i)
		{
			if ((*Frames)[i] > 0.0 && (*Frames)[i - 1] > 0.0)
			{
				Times.Add((*Frames)[i] - (*Frames)[i - 1]);
			}
		}
		Times.Sort();
		int32 Width = 0, Height = 0;
		Player()->GetViewportSize(Width, Height);
		UE_LOG(LogTemp, Display, TEXT("TOUR police: %.0f fps in the middle and %.0f in the slowest tenth, at %dx%d"), 1.0 / Times[Times.Num() / 2], 1.0 / Times[Times.Num() * 9 / 10], Width, Height);
	});
	return true;
}

#endif
