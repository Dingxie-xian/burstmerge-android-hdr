# BurstMerge Android HDR — RAW Integration

**English** | [简体中文](README.md)

This project is a streamlined Android port of [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge), focused on CPU Bayer RAW HDR alignment and merging. The upstream algorithm supports multi-frame merging; the current Android and C interfaces implement and test a fixed-ISO, two-exposure bracket. Developers can extend the source for other frame counts using the upstream flow as a reference, then test and evaluate their changes.

The current implementation selects the frame with the shorter actual exposure as the reference, then applies Standard local alignment and Spatial Robust Merge. Inputs should use the same lens, optics and crop. Output is linear Float32 Bayer: 0 is black and 1 is the reference frame's nominal white. Negative values and highlight headroom are retained. If alignment is unreliable, the result contains the short frame and a fallback reason.

## Noise-aware HDR fusion

Spatial merging combines noise estimates, inter-frame consistency and exposure weights. In reliably aligned static regions, combining frames may reduce some random noise. Motion, saturation or unreliable alignment can reduce comparison-frame contributions or cause fallback to the reference; results depend on the scene.

There is no separate post-merge multi-frame denoising module or denoising switch in the current engine. The optional `noiseProfile` helps estimate noise for fusion; omitting it uses image-based estimation and does not disable noise handling. `recoverHighlights` controls Bayer highlight recovery and is not a denoising switch.

## Build

Android 10 or later, arm64-v8a. Prepare JDK 17 or 21, Android SDK 36, NDK `28.2.13676358` and CMake `3.22.1`. Set `ANDROID_HOME` to the SDK or configure `local.properties` in this directory.

Run from the repository root. The AAR is written to `burstmerge-android/build/outputs/aar/burstmerge-android-release.aar`.

```powershell
.\gradlew.bat -p burstmerge-android assembleRelease
```

Add `-PburstmergeOpenmp=OFF` for a serial AAR. The pure C++17 static library is built from `src/main/cpp/burstmerge`. On desktop, serial mode is available when OpenMP is not installed:

```sh
cmake -S src/main/cpp/burstmerge -B build/core -DCMAKE_BUILD_TYPE=Release -DBURSTMERGE_OPENMP=OFF
cmake --build build/core
cmake -S src/test/cpp -B build/core-test -DCMAKE_BUILD_TYPE=Release -DBURSTMERGE_OPENMP=OFF
cmake --build build/core-test
ctest --test-dir build/core-test --output-on-failure
```

## Kotlin / Java

Add the AAR to the application. Construct two `RawHdr.Frame` objects with direct `ByteBuffer`s, row and pixel strides, four black levels at the crop origin, white level, actual exposure in nanoseconds and ISO. Optionally provide four `shot, read` noise pairs in the same CFA order. RAW16 is little-endian; each buffer's position points to the first crop pixel and its limit covers the last pixel. Keep the underlying images alive during the synchronous call.

```kotlin
RawHdr.merge(first, second, width, height, sensorX, sensorY, RawHdr.Cfa.BGGR, 4, true).use { result ->
    val row = FloatBuffer.allocate(result.width)
    result.copyRowsTo(row, 0, 1)
    println(result.diagnostics.status())
}
```

The CFA argument describes the full sensor origin; the result's `cropCfa` describes the crop's top-left arrangement. The result owns its data and can be read after the camera closes. Call `close()` when finished; repeated calls are safe. `diagnostics` exposes the short-frame index, alignment evidence, status, displacement and stage timings. Copy only the rows needed. The caller performs subsequent development.

## C ABI

[burstmerge_c.h](../src/main/cpp/burstmerge/include/burstmerge_c.h) defines v1. `bm_merge_v1` returns a handle that owns the output; `bm_output_view_v1` obtains a read-only Float32 pointer and metadata; `bm_destroy(&handle)` releases the result and clears the handle. Discard old views after destruction. Inputs are borrowed only for the duration of the synchronous call.

The standalone AAR includes `libburstmerge_android.so`, exporting JNI and the v1 C ABI. Static linking uses `libburstmerge_core.a`. The Android interface currently accepts two frames, and `frame_count` in the C ABI must be 2. Optional R/G/B ratios for highlight recovery are used only by the Bayer clipping-recovery step.

For a source build, use CMake `add_subdirectory` with `src/main/cpp/burstmerge` and link `burstmerge_core`. When linking an ARM64 static archive built with OpenMP, use the C++ linker and pass the matching NDK's `-fopenmp -static-openmp`. The shared library includes its required runtime.

## Corresponding source

```powershell
python tools/package_source.py build/outputs/source/burstmerge-engine-source.zip --engine --artifact burstmerge-android/build/outputs/aar/burstmerge-android-release.aar
```

The archive includes the engine, pinned upstream files, retained Dense/Frequency sources, toolchain notices, build scripts and core tests. When distributing a host APK, also retain the host source and configuration used to build it. See the [third-party licenses](../THIRD_PARTY_LICENSES.en.md).
