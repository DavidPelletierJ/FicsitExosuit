#include "FPAIcons.h"
#include "FicsitPowerArmorModule.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TextureResource.h"

namespace
{
	/**
	 * How each icon is made from a base-game icon. Colored parts of the base icon take Hue (degrees) with their
	 * saturation times Saturation; grey parts stay grey unless Tint > 0, which gives them that much of the hue
	 * (for metal icons like the Modular Frame, which have little color of their own).
	 */
	struct FIconRecipe
	{
		const TCHAR* Key;
		const TCHAR* Base;
		float Hue;
		float Saturation;
		float Tint;
	};

	const FIconRecipe Recipes[] = {
		// The suit is red (orange read too close to the Hazmat Suit), Mk.2 purple. Its own cell and charger and the racks are
		// FICSIT orange, Power Management blue.
		{ FFPAIcons::Suit, TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_256.IconDesc_HazmatSuit_256"), 0.f, 1.2f, 0.f },
		{ FFPAIcons::SuitMk2, TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_256.IconDesc_HazmatSuit_256"), 280.f, 1.2f, 0.f },
		{ FFPAIcons::SuitCell, TEXT("/Game/FactoryGame/Buildable/Factory/PowerStorage/UI/IconDesc_PowerStorage_256.IconDesc_PowerStorage_256"), 28.f, 1.1f, 0.3f },
		{ FFPAIcons::SuitCharger, TEXT("/Game/FactoryGame/Resource/Parts/Stator/UI/IconDesc_Stator_256.IconDesc_Stator_256"), 28.f, 1.1f, 0.35f },
		{ FFPAIcons::ModuleRack, TEXT("/Game/FactoryGame/Resource/Parts/ModularFrame/UI/IconDesc_ModularFrame_256.IconDesc_ModularFrame_256"), 28.f, 1.f, 0.45f },
		{ FFPAIcons::PowerManagement, TEXT("/Game/FactoryGame/Resource/Parts/AIlimiter/UI/IconDesc_AILimiter_256.IconDesc_AILimiter_256"), 215.f, 1.1f, 0.3f },
		// Power modules.
		{ FFPAIcons::BatteryCell, TEXT("/Game/FactoryGame/Resource/Parts/Battery/UI/IconDesc_Battery_256.IconDesc_Battery_256"), 125.f, 1.1f, 0.f },
		{ FFPAIcons::Capacitor, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/UI/PowerShard_256.PowerShard_256"), 50.f, 1.1f, 0.f },
		{ FFPAIcons::FuelGenerator, TEXT("/Game/FactoryGame/Buildable/Factory/GeneratorBiomass/UI/IconDesc_BiomassGenerator_256.IconDesc_BiomassGenerator_256"), 8.f, 1.1f, 0.25f },
		// Movement modules.
		{ FFPAIcons::SprintServos, TEXT("/Game/FactoryGame/Equipment/JumpingStilts/UI/IconDesc_SprintingStilts_256.IconDesc_SprintingStilts_256"), 0.f, 1.1f, 0.f },
		{ FFPAIcons::StrideAssist, TEXT("/Game/FactoryGame/Equipment/JumpingStilts/UI/IconDesc_SprintingStilts_256.IconDesc_SprintingStilts_256"), 120.f, 1.1f, 0.f },
		{ FFPAIcons::JumpBoosters, TEXT("/Game/FactoryGame/Buildable/Factory/JumpPad/UI/IconDesc_JumpPad_256.IconDesc_JumpPad_256"), 285.f, 1.1f, 0.f },
		// Jetpack: the module (thrust line) magenta, fuel-efficiency research amber, refill research teal.
		{ FFPAIcons::JetpackThrusters, TEXT("/Game/FactoryGame/Resource/Equipment/JetPack/UI/Jetpack_256.Jetpack_256"), 320.f, 1.1f, 0.f },
		{ FFPAIcons::JetpackFuel, TEXT("/Game/FactoryGame/Resource/Equipment/JetPack/UI/Jetpack_256.Jetpack_256"), 42.f, 1.1f, 0.f },
		{ FFPAIcons::JetpackRefill, TEXT("/Game/FactoryGame/Resource/Equipment/JetPack/UI/Jetpack_256.Jetpack_256"), 165.f, 1.1f, 0.f },
		// Flight (Mk.3): the gold suit, Hover Thrusters sky blue (its efficiency research amber), Boost Jets hot orange.
		{ FFPAIcons::SuitMk3, TEXT("/Game/FactoryGame/Resource/Parts/HazmatSuit/UI/IconDesc_HazmatSuit_256.IconDesc_HazmatSuit_256"), 45.f, 1.25f, 0.f },
		{ FFPAIcons::HoverThrusters, TEXT("/Game/FactoryGame/Equipment/HoverPack/UI/IconDesc_Hoverpack_256.IconDesc_Hoverpack_256"), 200.f, 1.1f, 0.f },
		{ FFPAIcons::HoverEfficiency, TEXT("/Game/FactoryGame/Equipment/HoverPack/UI/IconDesc_Hoverpack_256.IconDesc_Hoverpack_256"), 42.f, 1.1f, 0.f },
		{ FFPAIcons::BoostJets, TEXT("/Game/FactoryGame/Resource/Parts/RocketFuel/UI/IconDesc_PackagedRocketFuel_256.IconDesc_PackagedRocketFuel_256"), 18.f, 1.2f, 0.f },
		// Protection modules.
		{ FFPAIcons::FallDampeners, TEXT("/Game/FactoryGame/Buildable/Factory/LandingPad/UI/LandingPad_256.LandingPad_256"), 210.f, 1.1f, 0.f },
		{ FFPAIcons::ArmorPlating, TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/UI/IconDesc_ReinforcedIronPlates_256.IconDesc_ReinforcedIronPlates_256"), 0.f, 1.f, 0.45f },
		{ FFPAIcons::EnergyShield, TEXT("/Game/FactoryGame/Resource/Parts/MagneticFieldGenerator/UI/IconDesc_MagneticFieldGenerator_256.IconDesc_MagneticFieldGenerator_256"), 190.f, 1.1f, 0.f },
		{ FFPAIcons::AutoRepair, TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/UI/Inhaler_256.Inhaler_256"), 150.f, 1.1f, 0.f },
		// Hazard modules.
		{ FFPAIcons::GasFilter, TEXT("/Game/FactoryGame/Resource/Equipment/GasMask/UI/GasMask_256.GasMask_256"), 105.f, 1.1f, 0.f },
		{ FFPAIcons::RadiationShielding, TEXT("/Game/FactoryGame/Resource/Parts/IodineInfusedFilter/UI/IconDesc_HazmatFilter_256.IconDesc_HazmatFilter_256"), 70.f, 1.1f, 0.f },
	};

	constexpr int32 IconSize = 256;

	TMap<FString, UTexture2D*> Icons;

	const FIconRecipe* FindRecipe(const TCHAR* Key)
	{
		for (const FIconRecipe& Recipe : Recipes)
		{
			if (FCString::Strcmp(Recipe.Key, Key) == 0)
			{
				return &Recipe;
			}
		}
		return nullptr;
	}

	void RgbToHsv(float R, float G, float B, float& H, float& S, float& V)
	{
		const float Max = FMath::Max3(R, G, B);
		const float Min = FMath::Min3(R, G, B);
		const float Delta = Max - Min;
		V = Max;
		S = Max > 0.f ? Delta / Max : 0.f;
		if (Delta <= 0.f)
		{
			H = 0.f;
		}
		else if (Max == R)
		{
			H = FMath::Fmod((G - B) / Delta + 6.f, 6.f) / 6.f;
		}
		else if (Max == G)
		{
			H = ((B - R) / Delta + 2.f) / 6.f;
		}
		else
		{
			H = ((R - G) / Delta + 4.f) / 6.f;
		}
	}

	void HsvToRgb(float H, float S, float V, float& R, float& G, float& B)
	{
		const float Sector = FMath::Fmod(H * 6.f, 6.f);
		const int32 Index = FMath::FloorToInt(Sector);
		const float Fraction = Sector - Index;
		const float P = V * (1.f - S);
		const float Q = V * (1.f - S * Fraction);
		const float T = V * (1.f - S * (1.f - Fraction));
		switch (Index)
		{
		case 0: R = V; G = T; B = P; break;
		case 1: R = Q; G = V; B = P; break;
		case 2: R = P; G = V; B = T; break;
		case 3: R = P; G = Q; B = V; break;
		case 4: R = T; G = P; B = V; break;
		default: R = V; G = P; B = Q; break;
		}
	}

	/** Draws Base over a plain Background into the render target and reads it back (linear color). */
	bool DrawOver(UTextureRenderTarget2D* Target, UTexture2D* Base, const FLinearColor& Background, TArray<FLinearColor>& Out)
	{
		FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
		if (!Resource || !Base->GetResource())
		{
			return false;
		}
		{
			FCanvas Canvas(Resource, nullptr, FGameTime(), GMaxRHIFeatureLevel);
			Canvas.Clear(Background);
			FCanvasTileItem Tile(FVector2D::ZeroVector, Base->GetResource(), FVector2D(IconSize, IconSize), FLinearColor::White);
			Tile.BlendMode = SE_BLEND_Translucent;
			Canvas.DrawItem(Tile);
			Canvas.Flush_GameThread(true);
		}
		FlushRenderingCommands();
		return Resource->ReadLinearColorPixels(Out) && Out.Num() == IconSize * IconSize;
	}

	/** Halves an image (premultiplied average, so transparent edges don't darken). */
	TArray<FColor> Downsample(const TArray<FColor>& Source, int32 Size)
	{
		const int32 Half = FMath::Max(Size / 2, 1);
		TArray<FColor> Result;
		Result.SetNumUninitialized(Half * Half);
		for (int32 Y = 0; Y < Half; ++Y)
		{
			for (int32 X = 0; X < Half; ++X)
			{
				float R = 0.f, G = 0.f, B = 0.f, A = 0.f;
				for (int32 DY = 0; DY < 2; ++DY)
				{
					for (int32 DX = 0; DX < 2; ++DX)
					{
						const FColor& C = Source[FMath::Min(Y * 2 + DY, Size - 1) * Size + FMath::Min(X * 2 + DX, Size - 1)];
						const float Alpha = C.A / 255.f;
						R += C.R * Alpha;
						G += C.G * Alpha;
						B += C.B * Alpha;
						A += Alpha;
					}
				}
				FColor& Out = Result[Y * Half + X];
				Out.R = A > 0.f ? (uint8)FMath::Clamp(FMath::RoundToInt(R / A), 0, 255) : 0;
				Out.G = A > 0.f ? (uint8)FMath::Clamp(FMath::RoundToInt(G / A), 0, 255) : 0;
				Out.B = A > 0.f ? (uint8)FMath::Clamp(FMath::RoundToInt(B / A), 0, 255) : 0;
				Out.A = (uint8)FMath::Clamp(FMath::RoundToInt(A / 4.f * 255.f), 0, 255);
			}
		}
		return Result;
	}

	/** A UI texture with a full mip chain from an sRGB image. */
	UTexture2D* MakeTexture(const TArray<FColor>& Pixels, const FString& Name)
	{
		UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage(), FName(*FString::Printf(TEXT("FPAIcon_%s"), *Name)), RF_Transient);
		FTexturePlatformData* Data = new FTexturePlatformData();
		Data->SizeX = IconSize;
		Data->SizeY = IconSize;
		Data->SetNumSlices(1);
		Data->PixelFormat = PF_B8G8R8A8;
		TArray<FColor> Level = Pixels;
		for (int32 Size = IconSize; Size >= 1; Size /= 2)
		{
			FTexture2DMipMap* Mip = new FTexture2DMipMap(Size, Size, 1);
			Data->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Mip->BulkData.Realloc(Size * Size * sizeof(FColor)), Level.GetData(), Size * Size * sizeof(FColor));
			Mip->BulkData.Unlock();
			if (Size > 1)
			{
				Level = Downsample(Level, Size);
			}
		}
		Texture->SetPlatformData(Data);
		Texture->bNotOfflineProcessed = true;
		Texture->SRGB = true;
		Texture->CompressionSettings = TC_EditorIcon;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->NeverStream = true;
		Texture->UpdateResource();
		Texture->AddToRoot();
		return Texture;
	}

	UTexture2D* Recolor(UTextureRenderTarget2D* Target, UTexture2D* Base, const FIconRecipe& Recipe)
	{
		// Drawn once over black and once over white: the difference gives each pixel's alpha, the black one its color.
		TArray<FLinearColor> OverBlack;
		TArray<FLinearColor> OverWhite;
		if (!DrawOver(Target, Base, FLinearColor::Black, OverBlack) || !DrawOver(Target, Base, FLinearColor::White, OverWhite))
		{
			return nullptr;
		}

		const float TargetHue = FMath::Fmod(Recipe.Hue, 360.f) / 360.f;
		TArray<FColor> Pixels;
		Pixels.SetNumZeroed(IconSize * IconSize);
		for (int32 Index = 0; Index < Pixels.Num(); ++Index)
		{
			const FLinearColor& Dark = OverBlack[Index];
			const FLinearColor& Light = OverWhite[Index];
			const float Alpha = FMath::Clamp(1.f - ((Light.R - Dark.R) + (Light.G - Dark.G) + (Light.B - Dark.B)) / 3.f, 0.f, 1.f);
			if (Alpha < 1.f / 255.f)
			{
				continue;
			}
			const FLinearColor Straight(FMath::Clamp(Dark.R / Alpha, 0.f, 1.f), FMath::Clamp(Dark.G / Alpha, 0.f, 1.f), FMath::Clamp(Dark.B / Alpha, 0.f, 1.f), 1.f);
			const FColor Srgb = Straight.ToFColor(true);

			float H, S, V;
			RgbToHsv(Srgb.R / 255.f, Srgb.G / 255.f, Srgb.B / 255.f, H, S, V);
			if (S >= 0.18f)
			{
				H = TargetHue;
				S = FMath::Min(S * Recipe.Saturation, 1.f);
			}
			else if (Recipe.Tint > 0.f)
			{
				H = TargetHue;
				S = FMath::Max(S, Recipe.Tint * FMath::SmoothStep(0.05f, 0.2f, V));
			}
			float R, G, B;
			HsvToRgb(H, S, V, R, G, B);
			Pixels[Index] = FColor(
				(uint8)FMath::Clamp(FMath::RoundToInt(R * 255.f), 0, 255),
				(uint8)FMath::Clamp(FMath::RoundToInt(G * 255.f), 0, 255),
				(uint8)FMath::Clamp(FMath::RoundToInt(B * 255.f), 0, 255),
				(uint8)FMath::Clamp(FMath::RoundToInt(Alpha * 255.f), 0, 255));
		}

		// A copy on disk, to check the icons without opening the game's menus.
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(IconSize, IconSize, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FicsitPowerArmor"), TEXT("Icons"), FString(Recipe.Key) + TEXT(".png")));

		return MakeTexture(Pixels, Recipe.Key);
	}
}

void FFPAIcons::Generate()
{
	if (Icons.Num() > 0)
	{
		return;
	}
	const bool bCanDraw = FApp::CanEverRender() && GIsRHIInitialized;
	UTextureRenderTarget2D* Target = nullptr;
	if (bCanDraw)
	{
		Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage(), TEXT("FPAIconCanvas"), RF_Transient);
		Target->AddToRoot();
		Target->RenderTargetFormat = RTF_RGBA16f;
		Target->ClearColor = FLinearColor::Black;
		Target->InitAutoFormat(IconSize, IconSize);
		Target->UpdateResourceImmediate(true);
		FlushRenderingCommands();
	}

	int32 Made = 0;
	for (const FIconRecipe& Recipe : Recipes)
	{
		UTexture2D* Base = LoadObject<UTexture2D>(nullptr, Recipe.Base);
		if (!Base)
		{
			UE_LOG(LogFicsitPowerArmor, Warning, TEXT("Icon %s: missing base-game icon %s"), Recipe.Key, Recipe.Base);
			continue;
		}
		Base->AddToRoot();
		UTexture2D* Icon = nullptr;
		if (Target)
		{
			// Icons are UI textures that never stream, but make sure the full-size mip is there before drawing it.
			Base->SetForceMipLevelsToBeResident(30.f);
			Base->WaitForStreaming();
			FlushRenderingCommands();
			Icon = Recolor(Target, Base, Recipe);
			Made += Icon ? 1 : 0;
		}
		Icons.Add(Recipe.Key, Icon ? Icon : Base);
	}

	if (Target)
	{
		Target->RemoveFromRoot();
	}
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Icons: %d of %d recolored%s"), Made, UE_ARRAY_COUNT(Recipes),
		bCanDraw ? TEXT("") : TEXT(" (no renderer here, using the plain base-game icons)"));
}

UTexture2D* FFPAIcons::Get(const TCHAR* Key)
{
	if (UTexture2D* const* Found = Icons.Find(Key))
	{
		return *Found;
	}
	// Asked before Generate ran (or for an unknown key): fall back to the plain base icon.
	if (const FIconRecipe* Recipe = FindRecipe(Key))
	{
		UTexture2D* Base = LoadObject<UTexture2D>(nullptr, Recipe->Base);
		if (Base)
		{
			Base->AddToRoot();
		}
		return Base;
	}
	UE_LOG(LogFicsitPowerArmor, Warning, TEXT("Unknown icon %s"), Key);
	return nullptr;
}
