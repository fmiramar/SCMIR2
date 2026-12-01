# SCMIR2 — Cross-Platform SuperCollider Music Information Retrieval

**SCMIR2** is a modernized, fully cross-platform continuation of **SCMIR** (SuperCollider Music Information Retrieval, originally created by Nick Collins), supporting **macOS (`arm64` Apple Silicon & `x86_64` Intel), Linux (`x86_64` & `aarch64`), and Windows (`x64` & `arm64`)**.

All original `SCMIR*` SuperCollider class and method names (`SCMIR`, `SCMIRAudioFile`, `SCMIRSimilarityMatrix`, `SCMIRLive`, `GMM`, `HMM`, `NeuralNet`, `NaiveBayes`, `KNearestNeighbour`, `PPMC`, `MarkovModel`, `MarkovPool`, `SOM`, `SARDNET`, `VOGUE`) are **100% preserved** for drop-in compatibility with existing SCMIR code, papers, and examples.

---

## What's New in SCMIR2

- **True Cross-Platform Support (macOS, Linux, Windows):**
  - Replaced all Unix-only shell commands (`ps -ax | grep`, `rm`, `cat`, `ls`) with shell-free `argv` process spawning (`SequenceableCollection:unixCmd` / `Pipe.argv`) and event-driven `Condition` synchronization (~50x faster NRT turnaround, immune to spaces in `Application Support` or `Program Files`).
  - Fixed Windows NRT output routing, `.exe` executable resolution, temp directory management (`Platform.defaultTempDir`), and CPU core detection (`SCMIR.numcpus`) across macOS, Linux, and Windows.
- **Zero-Dependency C++17 Executables & Modern CMake (3.15–4.0+):**
  - Removed the external `libgsl` / `libgslcblas` requirement completely—all five C++ helper executables (`similaritymatrix`, `noveltycurve`, `gmm`, `hmm`, `NeuralNet`) are pure standard ISO C++17 and compile in ~2 seconds on Clang, GCC, and MSVC.
  - Replaced legacy `gmm-gmr` non-commercial headers with a clean-room GPL-3.0 C++17 K-Means++ / log-sum-exp EM + Jacobi symmetric eigensolver maintaining the exact SCMIR model format.
  - Fixed C++17 `throw(int)` compile errors in `NeuralNet`, a pointer segfault in `similaritymatrix` post-reduction mode, and fixed-width `<cstdint>` binary I/O across LP64/LLP64 platforms.
- **Zero External Quark Dependencies & Modern SC 3.14+ Compatibility:**
  - Built-in `SCMIRMatrix` and percentile calculation remove the hard dependency on the `MathLib` Quark.
  - Standard SuperCollider Quark repository layout (`SCMIR2.quark`, `Classes/`, `HelpSource/`, `examples/`) with no startup errors if optional Quarks (`KMeans`) are absent.
  - Updated `SCMIRLive` from deprecated `OSCresponderNode` to `OSCFunc` and enabled native `libsndfile` MP3 loading (with automatic cross-platform `lame` fallback).

---

## Prerequisites

1. **SuperCollider** (3.10+ recommended; tested on 3.14+)
2. **sc3-plugins** (specifically `SCMIRUGens`: `FeatureSave`, `Chromagram`, `SensoryDissonance`, `SpectralEntropy`, `AttackSlope`, `OnsetStatistics`, `BeatStatistics`, `KeyClarity`, `KeyMode`) — [https://github.com/supercollider/sc3-plugins](https://github.com/supercollider/sc3-plugins)

---

## Installation

### Option 1: Universal Release Zip (No Compiler Required — macOS, Linux, Windows)
1. Download **`SCMIR2-universal.zip`** from the repository's **Releases** (or GitHub Actions artifacts).
2. Extract the `SCMIR2` folder into your SuperCollider `Extensions` directory (in SuperCollider IDE: `File -> Open user support directory`, then open `Extensions/`):
   - **macOS:** `~/Library/Application Support/SuperCollider/Extensions/SCMIR2`
   - **Linux:** `~/.local/share/SuperCollider/Extensions/SCMIR2`
   - **Windows:** `%LOCALAPPDATA%\SuperCollider\Extensions\SCMIR2`
3. Recompile the Class Library (`Cmd+Shift+L` / `Ctrl+Shift+L`).

### Option 2: Install via SuperCollider Quarks or `git clone`
```supercollider
Quarks.install("https://github.com/<your-org-or-user>/SCMIR2");
thisProcess.recompile;
```
- **macOS:** Universal (`arm64` + `x86_64`) executables are pre-bundled in `scmirexec/macos/`.
- **Linux & Windows:** If prebuilt binaries for your architecture are not yet in `scmirexec/<platform>/`, `SCMIR` will **automatically compile them on first use** (or when you evaluate `SCMIR.buildExecutables`) as long as `cmake` and a C++17 compiler (`g++` / `clang++` / Visual Studio C++ Build Tools) are installed—no external C++ libraries needed!

### Manual C++ Build (Optional)
- **macOS / Linux:**
  ```bash
  ./scripts/build.sh
  ```
- **Windows (PowerShell):**
  ```powershell
  .\scripts\build.ps1
  ```

---

## Quick Start in SuperCollider

```supercollider
(
{
    var e, m, sections;
    // Extract 13 MFCCs + 12-bin Chromagram in NRT mode
    e = SCMIRAudioFile(Platform.resourceDir +/+ "sounds/a11wlk01.wav", [[MFCC, 13], [Chromagram, 12]]);
    e.extractFeatures();

    ["Frames:", e.numframes, "Features:", e.numfeatures].postln;

    // Self-similarity matrix & novelty section detection
    m = e.similarityMatrix(2, 2);
    sections = e.findSections(0, 2, 10);
    ["Detected sections (s):", sections].postln;

    { e.plotFeatures }.defer;
    { m.plot(4) }.defer;
}.fork;
)
```

See `HelpSource/Classes/SCMIRAudioFile.schelp`, `HelpSource/Classes/SCMIRSimilarityMatrix.schelp`, `HelpSource/Classes/SCMIRLive.schelp`, and the `examples/` folder for batch parallel extraction, beat/onset aggregation, DTW, GMM, HMM, and NeuralNet workflows.

---

## Running the Automated Test Suite

From a terminal with `sclang` on your `PATH`:
```bash
sclang tests/run_tests.scd
```

---

## License & Attribution

Released under the **GNU General Public License v3.0 or later** (see [COPYING](COPYING)).
- Original **SCMIR** library (v0.1–v1.6) by **Nick Collins** ([composerprogrammer.com](https://composerprogrammer.com)).
- Discrete HMM (`Source/hmm/dhmm.*`) by **Daniel Roggen** (BSD-2-Clause).
- Feedforward NeuralNet C++ base (`Source/NeuralNet/`) by **Chris Kiefer** (GPL-3.0).
- **SCMIR2** cross-platform architecture, CMake/CI pipeline, `SCMIRMatrix`, and clean-room GPL-3.0 C++17 GMM solver by SCMIR2 contributors.
