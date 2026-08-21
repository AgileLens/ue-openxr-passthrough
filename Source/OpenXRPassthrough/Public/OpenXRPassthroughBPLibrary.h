// Copyright Agile Lens. All Rights Reserved.
// Blueprint-callable wrapper around FOpenXRPassthroughModule's runtime toggle.

#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "OpenXRPassthroughBPLibrary.generated.h"

UCLASS()
class OPENXRPASSTHROUGH_API UOpenXRPassthroughBPLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Enable or disable PCVR passthrough at runtime (pause/resume the XR_FB_passthrough
	 * compositor layer). No-op on standalone Quest / Android XR, where the engine-native
	 * alpha-blend path is used instead and this plugin doesn't run.
	 */
	UFUNCTION(BlueprintCallable, Category = "OpenXR Passthrough")
	static void SetPassthroughEnabled(bool bEnable);

	/** True if the PCVR passthrough compositor layer is currently running. */
	UFUNCTION(BlueprintPure, Category = "OpenXR Passthrough")
	static bool IsPassthroughEnabled();

	/** True if XR_FB_passthrough was resolved on this runtime (false on Quest standalone, SteamVR, etc). */
	UFUNCTION(BlueprintPure, Category = "OpenXR Passthrough")
	static bool IsPassthroughAvailable();
};
