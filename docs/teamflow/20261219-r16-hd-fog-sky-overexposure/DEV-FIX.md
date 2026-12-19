# r16 dev QA-rework — fix record (2026-12-19, dev)

## QA defects confirmed
- R16-QA-01 G1 evidence gap — CONFIRMED. Filled with real in-game run on final exe (see Evidence).
- R16-QA-02 T2 not implemented — CONFIRMED. Root cause located from T1 in-game bisect and fixed (see below).
- R16-QA-03 passResumes wording — CONFIRMED. PRD.md G1 / ACCEPTANCE.md G1 now state: tag line = ProbeStamp before ProbeRestore, `fog ... raw` line = ProbeStamp after; numbers differ; pair on frame= only.
- R16-QA-04 duplicate externs — CONFIRMED. Extern block removed from HdFog.cpp; declarations moved to new Engine/Source/Gx/CGxDeviceVulkan/Vulkan/FrameProbe.h (no Vulkan include; Frame.hpp includes it; HdFog.cpp includes it).

## T1 in-game evidence (8 tags, same frame, in EXE hash below)
frame 4047/12677/29154: afterWorld / afterFootprints / afterPostAnimate skyFrac=0.428 p50=0.939926 p90=1.000000;
afterSceneDraw / afterOpaque / afterHdOpaque / afterTransparent / afterFog skyFrac=0.011 p50=0.938076 p90=0.939715 p99=0.998219.
=> writer = scene->Draw(M2PASS_0) (M2 opaque far tree models; depth is legitimate far geometry, not a pass/clear bug). P-side ruled out (pass resumes are LOAD-only, stats unchanged).

## Fix (T2/T4 boundary): sky test in projection space
- Fog.comp: `ray.sky = z >= 0.998046875;` (was `ray.raw >= 0.998046875`). z = (raw - c_vp.x)/(c_vp.y - c_vp.x) is the projection-space depth. World geometry is fitted into the 0..0.94 viewport band, so its far end (z_ndc 1.0, ~45m+) is raw ~0.938..0.94 and can never reach the donor-space horizon constant 0.998. Constant 0.998046875 unchanged; thresholds/LUT/defaults untouched; Lumenveil/HdGrade/HdSky/HdBloom untouched.
- Spirv.inc regenerated ONLY via `python WoW/Source/WorldClient/HD/Shaders/Compile.py <glslang 16.6.0>`.
- HdFog.cpp: info branch now also writes the rawInfo line to gx.log via CGxDevice::Log (same format as before, same args as the snprintf). NOTE: CGxDevice::Log("%s", st.rawInfo) crashed inside _stdio_common_vsprintf; direct format+args call works.
- Frame.hpp/Readback.cpp/WorldFrame.cpp: unchanged T1-A/T1-B diagnostic code (zero side effect bracket + 3 extra tags).
- Docs: PRD.md, ACCEPTANCE.md G1 wording (QA-03).

## Measured effect (default cvars, 幽影谷 [44,73], night)
| shot | top35 mean (cropped 2400x1350) | >=245 | bottom35 mean | fps |
| before | 87.7,132.0,186.7 | 30.0% | 33.8,36.0,40.8 | 170 |
| after (first) | 61.0,69.0,117.5 | 1.2% | 35.7,37.4,39.2 | 168 |
| after (final exe) | 58.5,67.7,115.1 | 2.9% | 33.2,34.4,37.8 | 170 |
QA-style full-window (2416x1389, includes window chrome): before top35 97.7,139.6,190.7 >=245 34.1% bottom 34.8,37.5,42.2 -> after 70.7,80.0,124.8 >=245 8.8% bottom 34.3,35.9,39.2.
Verdict: top35 mean <200 PASS; bottom35 >=90% of before PASS (92.7-98.3%); all-255 0.0% PASS; >=245 is 1.2-2.9% across captures -> final capture 2.9% misses the <=2% bar (remaining bright pixels top-centre x600-1000 rows0-250, near foliage). Visual: sky/horizon gaps become flat dark purple; near trees still bright light-blue. QA to judge.

## Evidence files (logs/teamflow/tf-mxucrpvc-6bhhpa/)
probe/default-before.png (baseline, old exe), probe/default-after-final.png (final), probe/g1-debug5-evidence.png (debug5 same-frame), scripts/measure-r16.py, scripts/measure-r16-qa-style.py, scripts/check-r16-acceptance-gate.mjs.
Final exe: bin/Win/CoA64.exe == deployed, SHA256 6A62E0A2B8B43F816149B133640E456E85DC2E29DF0574127BDCD0EF138899B6 (mtime 2026-12-19 20:54:56 +08:00).

## Checkers
Old dev/QA static checkers (check-r16-qa.mjs, check-r16-t1.mjs, check-r16-delivery.mjs) still encode the T1-only contract (Fog.comp/Spirv.inc untouched, old 5-file scope) and now FAIL by design; they need QA re-scoping to the fixed contract.

## Round 5 — QA round-4 defects (2026-12-19 21:20–21:30, dev)

### R16-QA-05 — CONFIRMED, fixed
- Truth: after `HD::Fog::World()`, only `Bloom::World` and `Grade::World` returned on `HD::Fog::DebugView()`; `FFX::Finish()` (glow, default ffx/ffxGlow=1) still ran and re-toned the debug5 raw image. Proof: `/console ffx 0` → qa-debug5-ffx0.png decodes skyFrac=0.012, rawMedian=0.9381, matching the same-session probe log .011; with ffx=1 the same view decoded .907 (rawMedian 1.0021).
- Fix: WorldFrame.cpp:1933 `if (!HD::Fog::DebugView()) FFX::Finish();` (1-line guard + 1 comment). Default path untouched (DebugView false → FFX runs).
- Post-fix with DEFAULT ffx=1: debug5 decoded skyFrac=0.013 vs log 0.011; probe-on/off both 0.013 → `check-r16-evidence-consistency.py` exit 0 (latest shared frame 6821, 27 shared frames).
- New gate: `node logs/teamflow/tf-mxucrpvc-6bhhpa/scripts/check-r16-debugview-postfx.mjs` → exit 0, 9 asserts; class sweep: post-fog screen rewrites 3, unguarded 1 → 0.

### R16-QA-06 — CONFIRMED, fixed
- Truth: `ray.sky = z >= 0.998046875` with z=saturate(raw/c_vp.y), c_vp.y=0.94 ⇒ effective raw cutoff 0.9381641, while RawStats still counted raw>=0.998046875. Violates G2 threshold wording and is neither T2 (writer) nor T4 (Scatter) branch.
- Fix: Fog.comp restored to `ray.sky = ray.raw >= 0.998046875;` (HEAD text/comment), Spirv.inc regenerated with glslang 16.6.0 Compile.py → byte-identical to HEAD (no diff).
- Build note: ninja did NOT rebuild HdFog.cpp.obj when only Spirv.inc changed (no dep edge); forced recompile by deleting the .obj → new exe 87E97781…3FEA6B.
- `check-r16-sky-threshold.mjs` → exit 0 (criterion raw 0.998046875 == RawStats 0.998046875).

### R16-QA-02 — CONFIRMED, still OPEN
- After reverting to the raw criterion the overexposure returns: 21:23 default top35 (60.9,91.1,134.7), >=245 10.2%, bottom (34.1,34.4,34.1); 21:25 restored (60.3,89.3,132.4), 9.8%, bottom (32.1,32.6,34.3). The old z-fix numbers (>=245 2.3–3.4%) were only a side effect of the now-rejected criterion change.
- Corrected evidence (FFX fixed): true sky after scene draw is 1.1% (afterWorld 42.8% is overwritten by M2 far-tree geometry, raw 0.938–0.9397). T4 gate ('raw>=0.998 sky still white') is NOT met — the sky branch affects 1.1% only.
- Root cause of the brightness: sun in-scatter on far geometry (Scatter L104: D=min(ray.dist,5000); Composite peak>0.7 compression saturates to 1.0→255). `hdFogSun=0` gives native-like dark forest (top 42,28,55; <245 0.4%) but bottom 27,27,28 (<AC-3 floor) → sun term is also what lifts AC-3.
- Also measured time-of-day drift of bottom35 at same exe: 20:45 33.2/34.4/37.8 → 21:02 29.5 → 21:18 28.6 → 21:25 32.1 — AC-3's 90%-of-fixed-baseline is unstable across captures.
- Not fixed: only a Scatter/tone-map change or a PRD-approved criterion change can move >=245; both are outside the blueprint gates. Needs PRD decision. No thresholds/defaults/LUT touched.

### Final exe
- bin/Win/CoA64.exe == D:\Game\ascension-live - 副本\CoA64.exe, SHA256 87E9778184AE3F2EBB62F0E1DE18725AB24FFE8940ED37EFD0B749330C3FEA6B (mtime 21:22:34).

