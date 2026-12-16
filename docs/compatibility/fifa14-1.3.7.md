# FIFA 14 1.3.7 on iPhone 17

This is a launch baseline and performance plan, **not a compatibility result**.
The decrypted v1.3.7 IPA is not in this repository. No v1.3.7 launch, match,
or 60-fps measurement is recorded here.

## Current evidence

- The [September 19 device retest](device-game-compatibility-2026-09-19.md#per-game-retest)
  reached FIFA 14's EA terms dialog on an iPhone 15 Pro Max, iOS 26.1. It had
  fixed missing `_NewAUGraph`, nil `NSPort` creation, and ioctl
  `0xc0644e03`. That report does not identify the game version and did not
  test a match.
- The iPhone 17 report is a different failure: LiveContainer's `dlopen` of
  `Documents/Applications/com.kdt.LiveExec32.app/LiveExec32` returns
  `code signature invalid` (`errno=85`). This rejects the **ARM64 runtime
  launcher** before the guest dyld or any ARM32 game code starts. It does not
  show whether FIFA renders, plays, or reaches its frame-rate limit.
- The same launcher error is reported in [LiveExec32 #45](https://github.com/LiveContainer/LiveExec32/issues/45).
  The maintainer's suggested certificate setup and the later report that the
  runtime had to be selected as LiveContainer's 32-bit emulator are setup
  checks, not game fixes. Resetting the phone is not the first step. Do not
  delete the FIFA container or LiveContainer's saves to diagnose this error.

## Gate 1: a signed runtime launches an ARM32 guest

Keep the existing game executable, assets, saves, and account files unchanged.
Use a separate copy of the data container when testing another runtime build.
Start with the [official runtime IPA](https://github.com/LiveContainer/LiveExec32/releases/tag/nightly)
whose release body names baseline `d385129`; its latest build at this report
was from 2026-11-20.

1. Back up the game's data container and record the exact iOS build,
   LiveContainer build, certificate, and selected runtime. This is a phone-only
   step; the game IPA is not needed in GitHub.
2. In LiveContainer, check JIT setup for the iOS build and confirm the
   development certificate belongs to the team that signed LiveContainer.
   Use LiveContainer's signing diagnostics, not the game's settings, if they
   report missing certificate data, a revoked certificate, or a team mismatch.
   Force-resign **LiveExec32**, not FIFA. If it still cannot be loaded, import
   the official runtime IPA as a fresh runtime instead of overwriting its
   installed bundle. Select that runtime as the default 32-bit emulator for FIFA.
   JIT-less signing and JIT debugging are separate requirements.
3. Import the [CI launch-smoke IPA](https://github.com/Dante102324/liveexec32/actions)
   from the branch's latest *Build LiveExec32* run. In LiveContainer, select
   the same fresh runtime and launch it. Its screen must show
   **“ARM32 guest running”**. A launch log should include a banner beginning
   `LiveExec32 version:` with the CI commit and branch. If the smoke app also
   fails at `dlopen`, stop here and fix the LiveContainer/signing or JIT setup;
   changing FIFA or its renderer cannot fix this gate.
4. Once the smoke app runs, launch FIFA 1.3.7 with its original SDK and Classic
   Mode, leaving the other per-app settings at their defaults. Record the first
   visible stage: terms, menu, match loading, kickoff, or match HUD. Do not
   select account services or purchases needed only for online play.

## Repeatable builds and checks

The fork's existing `.github/workflows/nightly.yml` can be run manually on a
topic branch. Its build now:

- builds `lc32-launch-smoke` against the guest iOS 10.3 SDK and packages its
  ordinary ARM32 app with the text above;
- runs `Scripts/audit-runtime-ipa.py` after packaging. The audit opens the IPA
  without extracting it, checks the iPhoneOS ARM64 launcher and both host
  frameworks, the ARM32 dyld and guest frameworks, a matching release version
  and build commit in the startup logs, and writes `packages/ipa-audit.json`
  with the IPA SHA-256; and
- uploads the smoke IPA as the separate `lc32-launch-smoke` workflow artifact.
  The runtime IPA is in the run's main artifact. Neither artifact contains the
  FIFA IPA or its saves.

The workflow does not run the runtime or a game. It can build and check package
layout without a Mac; the device still has to pass the smoke gate and FIFA
launch checks above. For local checks use `gmake -C test lc32-launch-smoke`,
then `python3 Scripts/audit-runtime-ipa.py packages/*.ipa --commit <full sha>`.
`docs/building.md` records the audit command. These build checks inspect
binary slices, not code signatures for installation on the phone.

## Gate 2: launch and one offline match

After the runtime passes the smoke app, retest FIFA from a cold launch. If the
runtime banner appears but the game aborts, capture `LiveExec32.log` and the
app crash report before changing source. Add a focused regression in the
owning guest or host framework for the first reproduced failure; do not add a
FIFA-name check, login emulation, or purchase emulation.

For wrong framing or touch coordinates, first compare the game's window/scene
bounds and touch coordinates with the drawable size, viewport, and OpenGL
renderbuffer size. For missing sound, identify which audio API the game uses
and test that bridge independently. Keep online-only or unavailable-service
failures separate from offline launch requirements. Do not count reaching a
menu as a match pass.

## Gate 3: measure the limiter and verify 60 fps

Acceptance is on the physical iPhone 17 with the original SDK and Classic Mode,
all three cold launches, one complete offline match, and two background/resume
cycles. Landscape framing, HUD legibility, aligned touch controls, and
in-match sound must survive both resumes in a separate data container.

Before changing emulator code, collect timestamps in an opt-in diagnostic
build for the game's render callbacks, actual draw commands, and successful
drawable presentation. The build defaults to off; request
`LC32_FRAME_DIAGNOSTICS=1` locally or the workflow's `frame_diagnostics`
input. It records every guest display-link callback, the OpenGL ES draw opcodes,
successful presents whose bound renderbuffer is a `CAEAGLLayer`, and every
64th OpenGL ES bridge dispatch. A "fresh" drawable present requires a draw
since the previous successful present. Every two seconds it writes one summary
to stderr with counts, rates, median/p95/max intervals, callback/present
durations, and sampled bridge duration. It does not read back pixels or log
each frame. Compare callback rate with fresh-frame rate, then A/B one change
at a time; the log includes the sampling divisor so the bridge figures are not
treated as complete call timings. The timing build wraps display-link callbacks
only when the normal `LC32_UIKIT_COMPATIBILITY` guest build is enabled.
`gmake -C test check-frame-diagnostics` compiles and exercises the diagnostic
API in the ordinary host-test workflow.

Use the same teams, stadium, and match settings for three two-minute
active-play sessions and a ten-minute warm session after a cold start. Count
fresh match frames, not display-link notifications alone. Report 60 fps only if
each session averages 59–61 fresh frames per second with a 95th-percentile
frame interval at most 20 ms, and the warm run holds the same bounds. Improve
only the bottleneck those measurements identify: presentation pacing if it
paces the game below its request, conversion/copy cost in a hot OpenGL ES or
audio bridge, or Dynarmic/thread waits when those dominate. If FIFA requests
or produces a stable lower cadence with idle capacity, keep the original
cadence and report the measured score. Do not patch the game executable,
duplicate frames, or replace the renderer to reach the target.

No test result for these gates is claimed by the implementation commit.
