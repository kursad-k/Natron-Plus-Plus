# Natron

Natron is a free, open-source, node-based video compositor (GPLv2), similar in functionality to Adobe After Effects, Foundry's Nuke, or Blackmagic Fusion. It is portable and cross-platform (GNU/Linux, macOS, and Microsoft Windows).

## Natron++

My goal with this fork is to improve Natron’s usability and performance and make G’MIC filters practical for day-to-day use.

Natron++ is based on Natron `RB-2.6`. The G’MIC changes live in the companion [OpenFX-G’MIC++ fork](https://github.com/kursad-k/openfx-gmic-Plus-Plus/tree/main).

![Natron++ workspace with a plasma preview in the Viewer, the Node Graph, Properties, and Node Search listing G’MIC filters](Documentation/images/natron-plus-plus-screenshot.jpg)

## New features

### Natron host

| # | Feature | What changed |
|---|---|---|
| 1 | Dockable Node Search | Ranks name matches, searches plugin descriptions, and centers new nodes in the visible graph when nothing is selected. |
| 2 | Viewer image clipboard | Copies the rendered Viewer image and pastes clipboard images into the Node Graph. Copy waits for the requested frame to finish rendering, fixing partial and stale copies. |
| 3 | Viewer render feedback | Shows render progress, elapsed time, and completion timing. |
| 4 | Adjustable Viewer gizmos | Adds a size control, larger handles, and clearer grab targets for Text and Transform. |
| 5 | One Undo per overlay drag | Undoes an entire repositioning drag, including dragging Text, in one step. |
| 6 | Numeric wheel editing | Scrolling over a numeric field changes its value while keeping the Properties panel in place. |
| 7 | Single-click Properties | A default-on preference opens Properties on a plain single-node click. Dragging and multi-selection keep their usual behavior. |
| 8 | Workspace restore | Restores saved layout and framing, collapsed panels, and zoom and pan in root and group Node Graphs. |

### OpenFX-G’MIC++

| # | Feature | What changed |
|---|---|---|
| 1 | G’MIC 4.0.4 engine and catalog | Pins the engine, exposes 418 descriptors, and fixes truncated choices and parameter parsing in filters including Rodilius and Kuwahara. |
| 2 | Self-contained portable plugin | The local bundle uses 105 pinned assets, including film LUTs, grain, fonts, and CNN weights. Missing resources produce explicit errors. The public asset set is under licensing review. |
| 3 | Multi-input socket handling | Validates input counts and roles for reviewed filters. Transfer Colors Multi has dedicated Source and Reference inputs. |
| 4 | Montage input stacks | Montage, Drawn Montage, Pack, Pack Sprites, and Layers to Tiles process connected images in socket order, with gaps allowed across the five sockets. |
| 5 | Film Simulation controls | Shows the preset dropdown for the active category. Randomize changes the category and preset while preserving the other settings. |
| 6 | Three Kuwahara methods | Adds Blender Classic and Blender Anisotropic alongside the existing G’MIC method. |
| 7 | Colors to Layers crash fix | Prevents a result-array overwrite when a filter returns too many images and reports truncation. |

## Performance improvements

| # | Improvement | What changed |
|---|---|---|
| 1 | Natron idle redraw | Updates Node Graph render indicators when state changes and runs their watchdog during active renders. |
| 2 | G’MIC thread budgeting | Honors the host’s per-effect thread budget and divides it among G’MIC’s parallel branches. |
| 3 | G’MIC release optimization | Compiles the G’MIC core with `-O3`. |
| 4 | Sharp Abstract | Parallelizes the bilateral grid. |
| 5 | CNN filters | Skips the accumulation lock when the work runs serially. |
| 6 | ROI rendering | Processes requested windows in Vibrance, Sepia, Color Blindness, Basic Adjustments, Equalize HSV, and Smooth Median. Smooth Median fetches the surrounding pixels it needs. |
| 7 | Kuwahara ROI | All three methods process padded windows where their settings allow it. Normalize and downsample modes use the full input. |

### Benchmarks

| # | Workload | Before | After | Result |
|---|---|---:|---:|---|
| 1 | Natron idle GPU 3D utilization | 1.424% | 0–0.023% | Average across idle sampling windows |
| 2 | Natron idle CPU usage | 1.390% | 0.017–0.103% | Share of one CPU core |
| 3 | Sharp Abstract | 10.562 s | 1.483 s | 7.12× whole-render speedup |
| 4 | Sharpen Deblur | 9.291 s | 1.485 s | 6.26× |
| 5 | Smooth Total Variation | 9.263 s | 1.932 s | 4.79× |
| 6 | Smooth Mean Curvature | 4.438 s | 1.339 s | 3.31× |
| 7 | Smooth Perona-Malik | 3.015 s | 1.582 s | 1.91× |
| 8 | Denoise CNN | 49.010 s | 30.629 s | 1.60× |
| 9 | Upscale CNN 2× | 231.085 s | 96.173 s | 2.40× |
| 10 | Smooth Median, radius 20 | 3,267.1 ms | 586.5 ms | 5.57× for the ROI |
| 11 | Smooth Median, radius 3 | 172.7 ms | 76.1 ms | 2.27× for the ROI |

The idle test used a visible background window on an RTX 5090. [Natron idle benchmark details](README_idle_gui_redraw.md#measurements)

The G’MIC whole-render comparisons used a 941×1672 frame with a 23-thread grant on a 24-core Windows 11 host. Smooth Median compares a 400×600 ROI with the full frame. Sharp Abstract’s filter call went from 10.044 s to 0.987 s (10.17×). Denoise CNN with a seven-thread grant went from 52.594 s to 25.926 s (2.03×).

Kuwahara ROI timing is pending. Details Equalizer’s filter call took 8.8% longer in the thread-budget benchmark. The early 4.0.4 cutover showed effectively flat Brushify and Convolve timings.

## Build from source

From the root of a Natron++ checkout, initialize the submodules and apply the OpenFX SDK patch for adjustable Viewer gizmos.

```sh
git submodule update --init --recursive
git -C libs/OpenFX apply --index ../../tools/patches/openfx-viewer-gizmo-scale.patch
```

Then follow the platform build instructions for [Windows](INSTALL_WINDOWS.md), [Linux](INSTALL_LINUX.md), [macOS](INSTALL_MACOS.md), or [FreeBSD](INSTALL_FREEBSD.md).

## Upstream Natron

[Source](https://github.com/NatronGitHub/Natron/tree/RB-2.6) · [User guide](https://natron.readthedocs.io/) · [Contributing](CONTRIBUTING.md) · [GPL license](LICENSE.txt)
