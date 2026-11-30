# BurstMerge Provenance and Android Changes

**English** | [简体中文](UPSTREAM.md)

- Upstream: [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge), pinned to commit [`1f845f972b88b35b91333b5de364ff25e9de9600`](https://github.com/HeMu32/BurstMerge/tree/1f845f972b88b35b91333b5de364ff25e9de9600).
- The [original AGPL-3.0 license](LICENSE) is retained byte-for-byte, with SHA-256 `8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef`. Copyright, provenance and third-party attribution notices remain in their original files.
- This directory contains `libburstmerge/include` and selected `src` files used for CPU alignment, merging, float images and camera-input reference. Dense and Frequency files are retained as upstream source; the phase-three production target builds Standard and Spatial only.

The table records the Android port's upstream-file changes as of 2026-11-21. Other included upstream files outside the table were left unchanged at that stage.

| Upstream file, relative to `libburstmerge` | Change |
| --- | --- |
| `src/align/align.cpp` | Added the `BURSTMERGE_NO_FREQUENCY` build switch and an error for the disabled branch. Standard's pyramid-based global search and `RefineTileField` call remain. |
| `src/align/align_warp.cpp`, `include/burstmerge/internal/align/align.h` | Added optional Bayer saturation and out-of-bounds footprints. Samples and flags use the same four tile displacements while retaining upstream interpolation weights. |
| `src/core/float_image.cpp` | ARM64 computes four float channels together for the half-resolution, four-site 5×5 box blur, preserving upstream edge clamping and accumulation order. Other inputs use the original implementation. |
| `src/core/pipeline_frame.cpp`, `include/burstmerge/internal/core/pipeline_frame.h` | Added a Bayer highlight-recovery entry point independent of `RawMetadata`. Noise estimation may reuse an existing blur, and sampled-row phase is fixed across parallel chunks. |
| `src/core/task_executor.cpp`, `include/burstmerge/internal/core/task_executor.h` | Added a per-calling-thread OpenMP parallelism limit. Parallel groups allocate threads according to the actual task count. |
| `src/merge/spatial.cpp`, `include/burstmerge/internal/merge/spatial.h` | Retained robust weights, highlight consistency, chroma suppression, exposure scales and clipping gates. Added optional sensor-footprint rejection masks, reference-blur reuse and contributing-cell counts; skipped an unused single-channel guide for multi-channel input; and allowed writes into the reference buffer. |

The [Android adaptation](../../src/main/cpp/burstmerge) is outside the upstream directory. `raw_input.cpp` reads RAW16 directly using the supplied strides. `memory_merge.cpp` orchestrates and reuses the algorithm for a two-frame, fixed-ISO bracket with actual shutter ratios, per-CFA black/white levels and Camera2 noise input. The core does not require the Adobe DNG SDK or PocketFFT; upstream file entry points and frequency-domain implementations are excluded from this build.

Phase 3B added `BURSTMERGE_NO_DENSE` to `src/align/align.cpp`. Standard continues to use the shared `align_common`, `align_pyramid` and `align_standard` code. Conditional compilation was added around OpenMP headers and runtime calls in `src/core/task_executor.cpp`; serial builds retain the same chunking algorithm. Phase 3A's alignment confidence and fallback are implemented in the Android adaptation layer.

Phase 3C added a known-best-score bound and a contiguous single-channel tile path for Standard SAD in `align_common.{h,cpp}`. The bound is passed to the argmin in `align.cpp` and `align_standard.cpp`, preserving candidate order and winning scores. Boundary tiles and other modes retain the original method. `align_pyramid.{h,cpp}` and `align.{h,cpp}` gained motion guides and an entry point accepting two prebuilt pyramids. Pyramid levels, blur, sampling coordinates and local propagation order remain unchanged.

Phase 3D extracted row sampling for the four-site 5×5 filter from `float_image.cpp` into the new `internal/core/bayer_box_blur.h`. Edge clamping, load order and division by 25 remain unchanged. `spatial.{h,cpp}` gained an option to compute the same blur on demand for the Standard four-site path with one comparison frame. Multiple-comparison and other algorithm paths retain the full-image blur.
