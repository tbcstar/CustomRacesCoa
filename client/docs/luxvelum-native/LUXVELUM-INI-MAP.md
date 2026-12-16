# LuxVelum ini keys (Lumenveil native port)

How the author's `WTF\Luxvelum.ini` is read by the native port, key by key.
The file is a **read-only overlay**: it is parsed, never written back, and it only
overrides keys the user actually put in it. This page is the record of what each
key does in the port and where it lands.

Source of truth for the key list: the user's current `Luxvelum.ini`
(`D:\Game\ascension-live - 副本\WTF\Luxvelum.ini`, 10,469 B, 54 keys, section `[LuxVelum]`).

Status on 2026-12-16: **53 keys applied, 1 intentionally ignored**
(`Lumenveil.log`: `53 keys applied, 1 ignored: Multisampling`).

## 1. Overlay mechanics

`Lumenveil.cpp` derives the overlay path from our own ini path
(`<dir>/CoAVolFog.ini` → `<dir>/WTF/Luxvelum.ini`), so production reads the client root's
`CoAVolFog.ini`. It then calls `ConfigStore::ReadLuxvelumOverlay()`, which

- strips `;`/`#` comments, keeps `Key = value` with keys case-insensitively matched,
- maps an int/float/alias/bool table onto `Config` fields (unknown values for a known
  key keep the field's default rather than aborting),
- leaves keys it has no honest meaning for in `kIgnoredKeys` and logs them with the reason,
- never writes the file (opened read-only; the log line says so).

Path printing goes through `LogUtf8Path()` (`Core/log.cpp`): ini paths arrive as ANSI
code page, the log is UTF-8, so the conversion happens at the call site. Before that fix
the log printed `D:\Game\ascension-live - ???\`.

## 2. Key table (54 keys)

Stage names: `model` = CPU fog model (`Core/fog_model.cpp`), `march` = `vf_march.hlsl`,
`shafts` = `vf_shafts.hlsl`, `composite` = `vf_composite.hlsl`, `water` =
`vf_water.hlsl` / `vf_water_reflect.hlsl`, `lamps` = lamp haze pass (`Renderer.cpp`),
`pipeline` = renderer state around the passes.

| Key | Field (`Core/config.h`) | Where it lands | Range in ini |
| --- | --- | --- | --- |
| `Enable` | `bool enable` | master gate, all passes | bool |
| `EngineHooks` | `bool hooks` | native path is always on; there is no DLL to hook | bool |
| `LightStay` | `bool lightStay` | `model`: lamp day share, lantern glow, window light and far light stay at their night weight | bool |
| `Overlay` | `bool overlay` | overlay/options page | bool |
| `OverlayKey` | `Hotkey overlayKey` | hotkey for the overlay | combo |
| `Quality` | `int quality` | `march`: layer step budget 1 low / 2 medium / 3 high | 1..3 |
| `Density` | `float density` | `march`: reference density | 0..4 |
| `Haze` | `float haze` | `march`: in-scatter turbidity | 0..4 |
| `GroundFog` | `float groundFog` | `march`: near-ground layer share | 0..2 |
| `FarFog` | `float farFog` | `march`: far layer share | 0..2 |
| `NoiseAmount` | `float noiseAmount` | `march` ← `c69.x`: density-field patch amplitude in `StepScales` | 0..1 |
| `NoiseScale` | `float noiseScale` | `c69.y` (× 40, clamped 0.05..8): patch frequency against the drift field | 0.001..1 |
| `NoiseWindSpeed` | `float noiseWindSpeed` | `c69.z` (× seconds × 0.2 yd/s): advection speed | 0..10 |
| `ClassicNoise` | `bool classicNoise` | `c71.x`: `march` uses the two-octave procedural patch instead of the textured drift noise | bool |
| `StockFog` | `int stockFog` | `model`: keep the client's fog depth as authored (1) or let our march own density (0) | 0/1 |
| `TransparentFog` | `bool transparentFog` | `c72` + stage `s14` → `composite`: the part a pixel gained after the liquids (see-through models, spells) keeps the client's own per-vertex fog instead of the fog of the surface behind it; 0 gives the whole scene the fog behind it | bool |
| `DataMode` | `int dataMode` | `model`: packs fog data to `fogdata.bin` (1) or builds it per session (0) | 0/1 |
| `ColorSpace` | `int colorSpace` | `model`: colour space used when colours are converted for upload | 0/1 |
| `SunScatter` | `float sunScatter` | `march`: sun in-scatter amount | 0..3 |
| `Ambient` | `float ambient` | `march`: ambient term on the fog colour | 0..3 |
| `Exposure` | `float exposure` | `composite`: exposure curve | 0..3 |
| `ClassicExposure` | `float classicExposure` | `composite`: classic response curve weight | 0..3 |
| `ClassicPhase` | `float classicPhase` | `c71.y`: exponent (0.25..4) applied to the patch scales | 0.25..4 |
| `LocalLights` | `bool localLights` | `lamps`: 0 zeroes the lamp haze term | bool |
| `LocalLightIntensity` | `float localLightIntensity` | `lamps`: lamp haze multiplier | 0..3 |
| `LocalLightPhase` | `float localLightPhase` | `c69.w` → `vf_lamps.hlsl` `LampPhase`: phase offset of the flicker | -0.9..0.9 |
| `InteriorAware` | `bool interiorAware` | `model`: interior density/far-fog path | bool |
| `InteriorDensity` | `float interiorDensity` | `model`: density share indoors | 0..2 |
| `InteriorFarFog` | `float interiorFarFog` | `model`: far fog share indoors | 0..2 |
| `GodRays` | `float godRays` | `composite`: god-ray strength | 0..3 |
| `GlowCompensation` | `bool glowCompensation` | `composite`: compensates the client's own glow amount | bool |
| `ForeverGlow` | `bool foreverGlow` | `c71.z` → `composite` `LinearLightGlow`: light glow gets a floor instead of falling back to the 0.4 threshold | bool |
| `ColorGrading` | `float colorGrading` | `c70.x` → `composite` `GradedColour`: share of the linear-space grade on both final returns | 0..1 |
| `FarClipMax` | `float farClipMax` | `pipeline`: guard for the client far clip | 0..1 |
| `MaxDistance` | `float maxDistance` | `model` + `march`: world depth bound of the march | yards |
| `Temporal` | `float temporal` | `composite`: history blend weight | 0..1 |
| `Underwater` | `bool underwater` | `pipeline`: keep rendering the fog while the camera is inside liquid | bool |
| `LiquidDepth` | `bool liquidDepth` | `pipeline`: write liquid surface depth samples for the water passes | bool |
| `Multisampling` | — | **ignored** (see §4) | — |
| `Water` | `bool water` | `pipeline`: 0 leaves the client's own water alone (no refracted surface, no water lamps) | 0/1 |
| `WaterQuality` | `int waterQuality` | `c67.y` → `water`: wave octaves and reflection detail; 1 = sky gradient only, 3 = full | 1..3 |
| `WaterWaves` | `float waterWaves` | `water` existing wave constants | 0..2 |
| `WaterWind` | `float waterWind` | `water`: wind column of the wave lookup, 0 = take the fog's wind | 0..10 |
| `WaterFoam` | `float waterFoam` | `c67.x` → `water`: shore foam band amplitude (0 = none) | 0..1 |
| `WaterReflections` | `float waterReflect` | `water` reflection weight | 0..1 |
| `WaterSpecular` | `float waterGlitter` | `water` glitter mix; `vf_water_reflect` scales it by quality | 0..1 |
| `WaterClarity` | `float waterClarity` | `water` absorption/colour depth | 0..1 |
| `WaterZoneColors` | `float waterZoneColors` | `c67.z` + `c68`: `water` base colour lerps toward the zone's fog colour by this share | 0..1 |
| `WaterRipples` | `float waterRipples` | `c28.x` (wave field gain) + `water` lamp ripples; 0 also parks the client's ripple cvar | 0..1 |
| `WaterClientSplashes` | `bool waterClientSplashes` | `pipeline`: with 0, `HoldClientWaterRipples` parks the client `waterRipples` cvar so its splash discs stop stacking under our surface | bool |
| `WaterDebugView` | `int waterDebugView` | `c67.w`: 1 normals, 2 foam mask, 3 rip height (water); 4 reflection, 5 glitter (reflect) | 0..5 |
| `DebugView` | `int debugView` | `composite`: staged debug outputs | 0..3 |
| `SunMarker` | `bool sunMarker` | `composite`: sun marker dot | bool |
| `LogLevel` | `int logLevel` | log verbosity | 0..2 |

## 3. Constants the port owns

Beyond the pre-existing march (`c0..c66`), composite (`c20..c33`) and water
(`c9..c15` lookups, `c23..c30` memory/rain/ripples/lamps) blocks, five constants were
added for the LuxVelum keys. They sit above every block already in use:

| Register | Payload | Set in |
| --- | --- | --- |
| `c67` | water LuxVelum `{foam, quality, debugView, 0}` | `Renderer.cpp` `DrawWater` |
| `c68` | water zone `{fog colour rgb, zone share}` | `Renderer.cpp` `DrawWater` |
| `c69` | noise `{amount, scale × 40, wind yards, local light phase}` | `Renderer.cpp` after the bank block |
| `c70` | grade `{colorGrading, 0, 0, 0}` | `Renderer.cpp` composite |
| `c71` | shape `{classicNoise, classicPhase, 0, foreverGlow floor}` | `Renderer.cpp` march |
| `c72` | transparent fog `{share, pre-late-draw copy bound, 0, 0}` | `Renderer.cpp` composite |

Shader side: `Core/shaders/vf_luxvelum.hlsli` declares them; `vf_march.hlsl`,
`vf_composite.hlsl`, `vf_water.hlsl`, `vf_water_reflect.hlsl` and `vf_lamps.hlsl`
include it. `Shaders/Compile.py` compiles the PS/VS sources to `Spirv.inc`; that
step must run after any `.hlsl`/`.hlsli` edit.

## 4. Intentionally ignored (1 key)

| Key | Why not | What it would need |
| --- | --- | --- |
| `Multisampling` | the option drives an MSAA depth resolve the original DLL did with NVAPI/RESZ against old drivers; our port uses the client's own AA and has no depth MSAA resolve step | a driver-specific depth resolve, or client MSAA plumbing that does not exist in the port |

It stays in the log's ignored list with its reason and is never counted as applied.

**TODO (`Multisampling`):** the port uses the client's own AA; if an NVAPI/RESZ
multisampled depth copy is wired up later, this key can be supported.

`TransparentFog` is no longer here. The copy the spell lights already take at the end of
the liquid pass (`m_effectBaseline`, **before** the client draws its see-through models)
is bound to the composite at stage `s14`; the difference between it and the final scene
copy is what those late draws added, and the share of the pixel that they are (luminance
of the difference against the pixel's own) is the mask. That part is blended back to the
scene colour, which carries the client's own per-vertex fog for it, and opaque pixels are
untouched. Needs a fresh copy: it is made whenever the effect-light pass runs
(`EffectLight` above 0), otherwise the key is inert for that frame.

## 5. Acceptance

Offline (no client start needed): `D:\DSH-source\.tmp-lvkeys\keytest` links
`Core/config.cpp` + `Core/log.cpp` and loads a copy of the overlay, printing the parsed
fields and the real log lines:

```
keytest.exe out.log "<client root>\CoAVolFog.ini"
keytest.exe out.log "D:\Game\ascension-live - 副本\CoAVolFog.ini"
```

Expected last lines:

```
Luxvelum.ini overlay (read-only, never written back): D:\Game\ascension-live - 副本\WTF\Luxvelum.ini, 53 keys applied, 1 ignored: Multisampling
Luxvelum.ini keys ignored on purpose: Multisampling - needs a driver MSAA depth resolve (NVAPI or RESZ)
```

In game (screenshot pairs):

- `Water=1` vs `0`: stand at a river bank. At 1 the surface has fine rolling waves, a white
  foam band hugging the shore (`WaterFoam=1`) and the sky reflected in it; at 0 the surface
  returns to the client's flat sheet with no foam.
- `ColorGrading=0` vs `1`: whole-frame grade — shadows deeper and highlights brighter
  (contrast +18%, saturation −25%). Look at the horizon band and inside shadows.
- `Multisampling` 1/2/4: nothing changes (expected, see §4).
- `TransparentFog=1` vs `0`: stand in fog at dusk and watch spell glows, particle trails and
  the see-through parts of buildings. At 1 those keep the client's own distance fog (a near
  glow stays readable, a far one still fades); at 0 they take the fog of the wall behind them
  and a glow right in front of you is washed out first.
- `NoiseAmount=0` vs `0.15`: distant ridges and hills no longer sit in a smooth grey wall;
  patchy density. `ClassicNoise=1` makes the patches coarse and procedural instead of the
  textured drift field; `ClassicPhase` 0.25→4 changes their edge sharpness.
- `LocalLightPhase=0` vs `0.9`: at night the road lamps and windows breathe more.
- `LightStay=0` vs `1`: stand in a city at midday. At 0 lamps are washed out; at 1 they keep
  their night glow.
- `WaterQuality` 1 vs 3: at 1 the far water is only a sky gradient (reflection early-out),
  at 3 the reflection is full detail with more wave octaves.
- `WaterDebugView=1..5`: water shows normals / foam mask / ripple height / reflection /
  glitter instead of the shaded surface.
- `WaterClientSplashes=0`: the client's own splash discs and wake trails are parked so they
  do not stack under the modern surface.

## 6. Rollback

Deleting `WTF\Luxvelum.ini` restores pure `CoAVolFog.ini` behaviour: the overlay read
happens once at the end of `ConfigStore::ReadFile()` and leaves no state behind
(`g_luxvelumOverlay` is only used for the log line).

## 7. Where the port implements this

`Engine/Source/Lumenveil/`:

- `Core/config.cpp` — key tables (`kIntSettings`, `kFloatSettings`, `kFloatAliases`,
  `kBoolSettings`, `kIgnoredKeys`), overlay read, applied/ignored log line.
- `Core/fog_model.{h,cpp}` — `FogParams`/`WaterParams` from `Config`.
- `Renderer.cpp` — `BuildFogParams`, `BuildWaterParams`, `DrawWater`, constant packing.
- `Core/shaders/vf_luxvelum.hlsli` + the shaders listed in §3.
- `WoW/Source/Ui/LumenveilInputs.cpp` — `engine::HoldClientWaterRipples`.
- `Lumenveil.cpp` — overlay path, water gate, per-frame hold/release.
