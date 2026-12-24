#pragma once

#include "TestField.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/SkyLight.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "ShaderCompiler.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

/** Takes pictures in a test world without opening a window. The editor must be able to draw: run it with -RenderOffscreen, not -nullrhi. */
struct FOffscreenCamera
{
	ASceneCapture2D* Actor = nullptr;
	USceneCaptureComponent2D* Lens = nullptr;
	UTextureRenderTarget2D* Film = nullptr;

	FOffscreenCamera(UWorld* World, int32 Width, int32 Height)
	{
		for (TActorIterator<AStaticMeshActor> Floor(World); Floor; ++Floor)
		{
			if (Floor->GetActorScale3D().Equals(FVector(200, 200, 1)))
			{
				Floor->SetActorHiddenInGame(true); // the test floor lies in the same place as the grass
			}
		}
		Actor = World->SpawnActor<ASceneCapture2D>();
		Lens = Actor->GetCaptureComponent2D();
		Film = NewObject<UTextureRenderTarget2D>(Actor);
		Film->InitCustomFormat(Width, Height, PF_B8G8R8A8, false);
		Film->TargetGamma = 2.2f;
		Lens->TextureTarget = Film;
		Lens->CaptureSource = SCS_FinalColorLDR;
		Lens->bCaptureEveryFrame = false;
		Lens->bCaptureOnMovement = false;
		Lens->bAlwaysPersistRenderingState = true;
		Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Lens->PostProcessSettings.MotionBlurAmount = 0;
		Lens->ShowFlags.SetTemporalAA(true);
		Lens->ShowFlags.SetAntiAliasing(true);
	}

	void Aim(const FVector& EyeCm, const FVector& TargetCm, float Fov)
	{
		Actor->SetActorLocationAndRotation(EyeCm, (TargetCm - EyeCm).Rotation());
		Lens->FOVAngle = Fov;
	}

	/** The sky light updates itself only for a player's view, so take its picture by hand once the sky is there. */
	static void LightSky(UWorld* World)
	{
		for (TActorIterator<ASkyLight> Sky(World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->bRealTimeCapture = false;
			Sky->GetLightComponent()->SetIntensity(1.f); // taken by hand it comes out brighter than in the game
			Sky->GetLightComponent()->MarkRenderStateDirty();
			Sky->GetLightComponent()->RecaptureSky();
		}
		World->SendAllEndOfFrameUpdates();
		USkyLightComponent::UpdateSkyCaptureContents(World);
	}

	/** Draws one frame. Several in a row are needed before the edges and shadows settle. */
	void Draw(UWorld* World)
	{
		World->SendAllEndOfFrameUpdates();
		Lens->CaptureScene();
		FlushRenderingCommands();
	}

	static bool IsBusy() { return GShaderCompilingManager && GShaderCompilingManager->IsCompiling(); }

	bool Save(const FString& File) const
	{
		FImage Image;
		return FImageUtils::GetRenderTargetImage(Film, Image) && FImageUtils::SaveImageByExtension(*File, Image);
	}
};

#endif
