# AGENTS.md

SONFORM Facet: a JUCE 9.0.2 physically modeled six-string guitar instrument (VST3 + Standalone; AU added on macOS). The DSP core is header-only C++17 with no external dependencies; the plug-in shell needs the vendored JUCE.

## Build & verify

```sh
# Full plug-in (Windows/VS: add -A x64)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# DSP-only, no JUCE build (fast; enough for engine work)
cmake -S . -B build -DFACET_PLUGIN=OFF && cmake --build build

# All checks / one check
ctest --test-dir build -C Release --output-on-failure
ctest --test-dir build -R facet_dsp
```

- There is no linter, formatter, or CI. `ctest` is the only automated verification.
- `build*/` is gitignored; never commit artefacts. Existing local dirs: `build-macos` (arm64) and `build-macos-universal`.
- `facet_editor` instantiates the real editor under `ScopedJuceInitialiser_GUI`, so it needs a GUI session. On macOS AppKit does not run a usable message loop in the console harness; `EditorChecks.cpp` has a `#if JUCE_MAC` path that invokes `ComboBox::onChange` and the deferred check directly. Preserve that branch when editing async editor checks.
- `JUCE-9.0.2/` is vendored in-tree (~3.4k files, the bulk of the repo). Do not edit it or search it broadly; scope searches to the root `*.h`/`*.cpp` files.

## Layout

- `FacetEngine.h` — header-only engine: modal synthesis, string assignment, legato/slide, strum, capo. `FacetModes.h` and `FacetSlideRub.h` are large precomputed numeric tables (modal coefficients, rub loop); no generator is checked in, so do not hand-edit values.
- `Plugin.cpp` — `FacetProcessor`: APVTS parameters, MIDI/MPE routing, lock-free UI→audio FIFO (`UiEvent`), telemetry through `AtomicFretboardState`.
- `FacetEditor.h` — entire UI in namespace `guitar_ui`. The editor never calls `FacetEngine`; it uses callbacks (`onFretPluck`, `onFretRelease`, `onKeyswitch`, panic) plus a `FretboardSnapshot`.
- `FacetMpe.h` / `FacetKeyswitchMap.h` / `FretboardState.h` — MPE state machine, keyswitch defaults and swap rules, shared atomics.
- `Checks.cpp` (`facet_dsp`) and `EditorChecks.cpp` (`facet_editor`) are hand-rolled harnesses: `require(cond, msg)` plus a `main()` calling check functions. Add new checks in that style rather than adopting a framework.

## Conventions that differ from defaults

- String index `0` is the lowest (6th) string. Dedicated-string MIDI channels 2–7 map strings 6→1; channel 1 is auto-select with keyswitch locks. MIDI Guitar mode is different: channels 1–6 map strings 1–6 by default, reversed by `lowFirst`. UI-generated notes use channels 17–22 (`FacetEngine::firstEditorChannel`) — do not collide with 1–7.
- Note names use the Kontakt convention: MIDI 60 displays as **C3** (`guitar_ui::octaveForMiddleC = 3`). Never "correct" this to C4.
- Keyswitch actions/notes live only in `FacetKeyswitchMap`; editor combo IDs are `keyswitchNote_<action>`. Assignable notes are strictly below C1 or above C6; assigning an occupied note swaps bindings.
- `FacetKeyswitchMap::Row` intentionally has no default member initializer (unlike typical structs) so the `constexpr` tables compile under Clang; do not restore `= nullptr`.
- Version comes from `project(Facet VERSION ...)` in `CMakeLists.txt` and flows into the bundle and installer; bump it there only.
- Editor fonts are Windows faces (`Segoe UI`, `Consolas`, `Segoe Script`) and fall back silently on macOS; do not treat font-size differences in screenshots as layout regressions without checking bounds.
- `README.md` and `RELEASE.md` are bilingual (Chinese + English). Update both halves together.

## Useful harness modes

`FacetEditorChecks` doubles as a dev tool. Its path is `build/FacetEditorChecks_artefacts/Release/FacetEditorChecks` (JUCE always includes the config folder):

- `--benchmark` — prints DSP timing per sample rate / block size / phrase.
- `--preview out.png` — snapshots the editor. `--preview-settings out.png`, `--preview-technique out.png`, and `--preview-keyswitches out.png` snapshot those views. Faster than a DAW for UI verification.

## Release

- `build-installer.ps1` (Windows, Inno Setup 6.4+) builds `dist/*.exe` + `.sha256`. It refuses to run unless `HEAD` matches tag `v<version>`, the worktree is clean, and the tagged tree contains no media/artefact files.
- Releases target Windows x64; macOS builds (including AU) are supported by CMake but are not part of the published installer flow.
