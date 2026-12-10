# NuVerb v1.0.0 — Phase 1 build (Victor, code)

Studio echo-chamber + plate reverb. "NuVerb by Nu Legacy", NuWorld Inc.
VST3 + Standalone (AU on macOS). AAX comes later through the established
Avid/PACE path, same as NuVox/NuMic.

## Modes (Dec 9, 2026 consolidation — six)
Small Room · Echo Room · Pure Plate · Hall · Church · Concert Hall.
Small Plate is folded into Pure Plate at size **Small**.

## How it works
Echo-chamber method, drawn on the face: a fixed **speaker** plays the voice
into a 3D room; a **microphone** picks it back up. **Distance** slides the mic
(pre-delay + onset, bench-proven). Every room and the plate carry a
**Small / Medium / Large** size switch (opens on Medium) — size changes the
room geometry itself, not just the decay time.

- **Speakers** (what feeds the room): Grand Cabinet, Focus Box, Heritage Hi-Fi.
  Fitted per room by default (Small Room → Focus Box; Echo Room / Hall /
  Concert Hall → Grand Cabinet; Church → Heritage Hi-Fi), freely changeable,
  and the choice is remembered (state-saved).
- **Microphones** (what hears the room): Warm Amber (default), Clear Crystal,
  Dark Velvet. The mic is matched to the singer and does NOT change with the
  room.
- **Pure Plate**: no room/speaker/mic. Its own control is **Brightness**.
  Sizes Small/Medium/Large are three real plate sizes (bench-proven decay
  separation at matched settings).
- **Bypass**: true bypass (bit-exact, bench-proven). On the face the room
  goes dark, controls grey out, and the sign flips ON AIR → OFF AIR; plates
  lose their glow the same way.

## Bench verification
`NuVerbTest` (Tests/TestMain.cpp) — 14 measured checks, all passing on the
Phase 1 tree (see Duke-Verification report in the staged build folder).
`NuVerbRender` renders a WAV through Echo Room / Pure Plate at the approved
defaults for A/B listening prep. `NuVerbShot` snapshots the editor for face
checks.

## Build (Linux dev tree)
JUCE 8.0.4 from `../JUCE` or the shared dev-tree checkout. On this VM the
X11 dev headers live in the pro-tools-plugin-src/x11-dev folder — export
C_INCLUDE_PATH / CPLUS_INCLUDE_PATH / LIBRARY_PATH pointing at it before
configuring (house pattern, same as NuMic/NuVox).

## Build (Windows)
See `build-windows.ps1`. The GitHub Actions route used for NuVox/NuMic
applies unchanged; no push has been made for NuVerb yet.

## Names
All product/character names are working names pending Evelyn's written
clearance. No third-party brand names appear on the face or in copy.
