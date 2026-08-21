# UE OpenXR Passthrough

![OpenXR Passthrough: PCVR passthrough via XR_FB_passthrough, no Meta XR Plugin dependency](.github/social-card.png)

A lightweight Unreal Engine plugin that enables Meta Quest **passthrough on PCVR (Quest Link / Air Link)** using the raw `XR_FB_passthrough` OpenXR extension, **without** taking a dependency on the Meta XR Plugin (OculusXR).

Useful if you want passthrough in your PCVR project but want to stay on vanilla OpenXR for portability, avoid vendor SDK lock-in, or ship to non-Meta targets from the same codebase.

## What It Does

- Registers as an `IOpenXRExtensionPlugin`, so UE's OpenXR runtime picks it up automatically with no manual wiring
- Requests `XR_FB_passthrough` and `XR_EXT_composition_layer_inverted_alpha` as optional extensions (gracefully degrades if unavailable)
- Auto-detects PCVR vs standalone by checking supported blend modes:
  - **PCVR (OPAQUE only):** creates a fullscreen `XR_FB_passthrough` layer as a compositor underlay, flips `xr.OpenXRInvertAlpha` / `OpenXR.AlphaInvertPass` CVars so UE's alpha convention (0 = opaque) renders correctly through Quest Link
  - **Standalone Quest (ALPHA_BLEND available):** defers to engine-native alpha blending. This plugin does nothing, since standalone doesn't need `XR_FB_passthrough`.
- Exposes a runtime toggle: `SetPassthroughEnabled(bool)` on the module
- Handles `XR_FB_passthrough` state events (reinit required, non-recoverable errors)

## Why This Exists

The official path for Quest Link passthrough in UE is the Meta XR Plugin, which is a ~500 MB dependency and pulls in a lot of Meta-specific code. If your project is OpenXR-first and you want to keep your plugin surface minimal, this is a ~500-line alternative that does one thing well.

## Requirements

- Unreal Engine **5.1+** (developed and tested on 5.7)
- Windows 64-bit target for passthrough to actually do anything (see Platform Support below)
- Meta Quest with Quest Link / Air Link enabled, Oculus PC app installed
- UE's built-in OpenXR plugin enabled (`OpenXR`)

## Platform Support

**Compiles for Win64 only.** The module is gated via `PlatformAllowList: ["Win64"]` in the `.uplugin`, so it's automatically skipped when you package for any other platform. You can safely leave the plugin enabled in a cross-platform project (e.g. one that ships to both Win64 and Android) — non-Win64 builds just won't include the module.

Why Win64 only:

- **Standalone Quest / Android:** `XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND` is supported, so the engine-native path (`SetEnvironmentBlendMode(AlphaBlend)` in Blueprint/C++) works without needing `XR_FB_passthrough`. This plugin would be redundant.
- **Other PCVR runtimes (SteamVR, etc.):** `XR_FB_passthrough` is a Meta-specific extension. Those runtimes don't expose it.

## Installation

1. Clone or copy into your project's `Plugins/` folder:
   ```
   YourProject/
     Plugins/
       OpenXRPassthrough/        <-- this folder
   ```
2. Regenerate project files (right-click `.uproject` → **Generate Visual Studio project files**)
3. Rebuild. The plugin is `EnabledByDefault: true` and registers itself automatically.
4. Add these to your project's `Config/DefaultEngine.ini` under `[/Script/Engine.RendererSettings]` (see **Required Project Settings** below) — the plugin can create the passthrough layer correctly and still render solid black without them.

Or as a git submodule:
```bash
cd YourProject/Plugins
git submodule add https://github.com/AgileLens/ue-openxr-passthrough.git OpenXRPassthrough
```

## Required Project Settings

The plugin's compositor underlay does nothing visible unless your project's alpha actually survives
to the swapchain. In `Config/DefaultEngine.ini`:

```ini
[/Script/Engine.RendererSettings]
r.PostProcessing.PropagateAlpha=1

[/Script/OpenXRHMD.OpenXRHMDSettings]
xr.OpenXRInvertAlpha=False
```

`r.PostProcessing.PropagateAlpha` is the desktop/D3D post-process path's alpha-propagation flag —
**`r.Mobile.PropagateAlpha` alone (the Android-path equivalent) does not cover PCVR.** Without it, the
post-process pipeline collapses alpha back to opaque after tonemapping: the plugin logs `Passthrough
CREATED and RUNNING` and the composition layer is genuinely there, but every pixel renders solid black
anyway because none of your scene's alpha ever reaches the compositor.

**Do not force-pin `xr.OpenXREnvironmentBlendMode`** (e.g. to `3`/AlphaBlend) in `DefaultEngine.ini` or
a device profile. The plugin auto-negotiates PCVR vs standalone by reading the runtime's *actual*
supported blend modes — pinning the requested mode overrides that and makes every `xrEndFrame` call
fail with `XR_ERROR_ENVIRONMENT_BLEND_MODE_UNSUPPORTED` on Quest Link (which only ever reports
`OPAQUE`). Leave the CVar unset and let it auto-negotiate.

## Usage

Once installed, passthrough activates automatically when the OpenXR session starts on PCVR. No Blueprint wiring needed for the base case.

### Runtime toggle

Blueprint-callable out of the box — no wrapper needed. `UOpenXRPassthroughBPLibrary` exposes:

- `Set Passthrough Enabled (bool)` — pause/resume the compositor layer
- `Is Passthrough Enabled` — currently running?
- `Is Passthrough Available` — was `XR_FB_passthrough` resolved on this runtime?

From C++:

```cpp
#include "OpenXRPassthrough.h"

// Somewhere with module access
auto& Module = FModuleManager::LoadModuleChecked<FOpenXRPassthroughModule>("OpenXRPassthrough");
Module.SetPassthroughEnabled(true);   // resume
Module.SetPassthroughEnabled(false);  // pause

if (Module.IsPassthroughAvailable()) { /* extension present */ }
if (Module.IsPassthroughEnabled())   { /* currently running */ }
```

All three are no-ops (return false) on platforms where this plugin's module doesn't run (standalone
Quest, SteamVR, etc.) — safe to call unconditionally from shared Blueprints.

**Blueprint toggle recipe** — a self-contained flip-flop, no project-specific setup required:

```
CustomEvent "TogglePassthrough"
  -> FlipFlop
       A/B (exec) -> Set Passthrough Enabled (Enable = Is A)
```

Wire both `A` and `B` exec outputs into the same `Set Passthrough Enabled` call, and feed its `Enable`
pin from FlipFlop's `Is A` output — each call flips the current state. If your project also has scene
geometry it hides/shows for passthrough (a full-screen backdrop, a "PassthroughVisible" actor tag,
etc.), drive that from the same `Is A` bool so everything switches in lockstep.

### Scene transparency

For scene geometry to composite correctly over passthrough, your materials/scene must output **alpha = 0 where you want passthrough to show through** (UE's convention). The plugin handles the alpha inversion needed for Quest Link at the compositor level. You just need to make sure your background/sky/masked surfaces write zero alpha.

**Included material:** `Content/Content/Materials/M_PassthroughAlpha` (+ instances `MI_PassthroughAlpha_01/02/03`) ships with the plugin — a self-contained `BLEND_AlphaHoldout` material (no external texture/asset dependencies). Assign it to any mesh and that mesh shows real-world passthrough wherever it's visible, regardless of what's behind it in the scene. `AlphaHoldout` is a first-class UE blend mode built for exactly this ("punch a hole" compositing) — more robust than a hand-rolled translucent/alpha=0 material, since it sidesteps the post-process alpha-propagation edge cases above entirely.

## Things to Try

1. **Install as a git submodule:** `cd YourProject/Plugins && git submodule add https://github.com/AgileLens/ue-openxr-passthrough.git OpenXRPassthrough` — right-click the `.uproject` to regenerate project files, then rebuild. The plugin is `EnabledByDefault: true` and registers itself automatically.
2. **Test passthrough in the editor on PCVR:** With Quest Link or Air Link active, click **Play in VR** in the editor. Passthrough activates automatically on `xrSessionBegin` — no Blueprint wiring or extra config needed for the base case.
3. **Toggle passthrough at runtime from C++:**
   ```cpp
   auto& Module = FModuleManager::LoadModuleChecked<FOpenXRPassthroughModule>("OpenXRPassthrough");
   Module.SetPassthroughEnabled(false);  // pause
   Module.SetPassthroughEnabled(true);   // resume
   ```
   Wrap in a `UBlueprintFunctionLibrary` to expose to Blueprints.
4. **Verify standalone Quest behavior:** Package for Android and run on-device — confirm the plugin does nothing. Standalone headsets support `XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND` natively, so this plugin's code is excluded from non-Win64 builds entirely via `PlatformAllowList`.
5. **Read the source:** Open `Source/OpenXRPassthrough/Private/OpenXRPassthrough.cpp` (~500 lines). The `AddCompositionLayerProvider` method is the core — it inserts the `XR_FB_passthrough` underlay and sets alpha-blend flags on the projection layer each frame.
6. **Punch a hole in a mesh:** Drop any static mesh into your level and assign `M_PassthroughAlpha` (ships with the plugin, see **Scene transparency** below) — it shows real-world passthrough through that mesh regardless of what's behind it, using UE's `BLEND_AlphaHoldout` mode.
7. **Wire the runtime toggle:** Add the FlipFlop recipe under **Runtime toggle** above to a hand-menu button or input action — confirm passthrough pauses/resumes live without restarting the session.

## How It Works (For the Curious)

Standalone Quest supports `XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND`, so UE's native path (`SetEnvironmentBlendMode(AlphaBlend)`) works. Quest Link, however, only reports `OPAQUE`. The Meta compositor on the Quest side doesn't forward alpha-blend semantics over Link.

The workaround: instead of relying on the environment blend mode, this plugin creates an `XR_FB_passthrough` fullscreen layer and inserts it as an **underlay** (index 0) in the composition layer list each frame. The projection layer then gets `BLEND_TEXTURE_SOURCE_ALPHA_BIT | UNPREMULTIPLIED_ALPHA_BIT` set, so the compositor uses the projection layer's alpha to reveal the passthrough underneath.

Quest Link also doesn't support `XR_EXT_composition_layer_inverted_alpha`, so the plugin disables `xr.OpenXRInvertAlpha` (the compositor-level hint) and enables `OpenXR.AlphaInvertPass` (a render pass that flips alpha in-pixel before swapchain submission) to translate UE's 0=opaque convention into the 1=opaque convention the compositor expects.

## License

MIT. See [LICENSE](LICENSE).

## Contributing

Issues and PRs welcome. This was extracted from a working project (Quest 3 + Galaxy XR co-location app), so it's pragmatic, not exhaustive. Missing features and rough edges very possible. File an issue if something's off.

## Credits

Built by [Agile Lens](https://www.agilelens.com) for the MarkerPlugin co-location project. Extracted as a standalone plugin so the rest of the UE XR community can skip the Meta XR Plugin dependency for basic passthrough.
