# BurstMerge Android HDR — RAW Exposure Bracketing Core

**English** | [简体中文](README.zh-CN.md)

**An open-source Bayer RAW HDR merging core for Android**

BurstMerge Android HDR is a streamlined Android port of [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge). It aligns and merges bracketed RAW exposures in the Bayer domain and produces linear Float32 Bayer HDR. A standalone C++17 core and Android interface make it suitable for integration into camera applications and other RAW processing pipelines.

## Why this project

Mobile HDR integration involves more than the quality of a merge algorithm: dependencies, data movement and per-frame processing also matter. This project retains BurstMerge's local alignment and robust merge while concentrating on a reusable RAW HDR core.

For a pipeline that ultimately needs a color image, merging in the Bayer domain lets the caller demosaic the merged result once. This can reduce per-frame image processing and memory traffic; the actual benefit depends on the device, scene and downstream pipeline.

## Features

- **Bayer-domain merging:** preserves the four CFA sampling positions and produces linear Float32 Bayer for downstream development.
- **Local alignment and motion-robust merge:** retains Standard tile refinement and Spatial Robust Merge, with alignment diagnostics and fallback status.
- **Exposure and sensor metadata:** accepts actual exposure times, per-site black levels, white levels and optional sensor noise profiles; handles strides, crops and saturation footprints.
- **Noise-aware fusion:** uses noise estimates and inter-frame consistency in the merge weights. Reliable, static regions may benefit from reduced random noise. There is currently no separate multi-frame denoising switch.
- **Independent mobile core:** C++17, Android NDK and JNI; CPU-first with optional OpenMP. The production core requires no DNG SDK, Vulkan, demosaicing or camera UI.

Upstream BurstMerge supports merging multiple comparison frames. This port currently implements and tests **two exposures at a fixed ISO**: the Android and C interfaces accept two frames. Developers can extend the input and orchestration for additional frames using the upstream multi-frame flow as a reference, then evaluate the changes on their own devices and scenes.

## Processing flow

```text
Two RAW16 frames + capture metadata (current version)
    → Unpack, calibration and four-site CFA separation
    → Optional Bayer highlight recovery
    → Local alignment and reliability assessment
    → Noise estimation, clipping checks and Spatial robust merge
    → Float32 Bayer + reference exposure and processing status
```

The input supports the four standard Bayer patterns, crop offsets and different row and pixel strides. Output is tightly packed in sensor orientation: 0 is black and 1 is the short-exposure nominal white, with negative values and highlight headroom retained. The default is four CPU threads. Capture control and subsequent image development are the caller's responsibility.

## Build

Requirements: JDK 17 or 21, Android SDK 36, NDK `28.2.13676358` and CMake `3.22.1`. Set `ANDROID_HOME` or configure `local.properties`. The minimum is Android 10 (API 29); the AAR currently targets arm64-v8a.

```sh
git clone https://github.com/Dingxie-xian/burstmerge-android-hdr.git
cd burstmerge-android-hdr
```

On Windows:

```powershell
.\gradlew.bat -p burstmerge-android assembleRelease
```

On Linux or macOS, use `./gradlew -p burstmerge-android assembleRelease`. The output is `burstmerge-android/build/outputs/aar/burstmerge-android-release.aar`. Add `-PburstmergeOpenmp=OFF` for a serial build. The AAR contains the project license and applicable NDK notices.

For desktop C++ tests, use the commands below. If OpenMP is unavailable, add `-DBURSTMERGE_OPENMP=OFF` to the first command.

```sh
cmake -S src/test/cpp -B build/core-test -DCMAKE_BUILD_TYPE=Release
cmake --build build/core-test
ctest --test-dir build/core-test --output-on-failure
```

## API

Java and Kotlin callers use `app.flash.burstmerge.RawHdr`. For each frame, provide a direct `ByteBuffer`, strides, four black levels at the crop origin, white level, actual exposure time and ISO; a sensor noise profile is optional. Keep the underlying camera images alive during the synchronous call. The buffer position must identify the first crop pixel and the limit must cover the last valid pixel.

```kotlin
val first = RawHdr.Frame(firstBuffer, firstRowStride, firstPixelStride,
    firstBlackLevels, firstWhiteLevel, firstExposureNs, iso, firstNoiseProfile)
val second = RawHdr.Frame(secondBuffer, secondRowStride, secondPixelStride,
    secondBlackLevels, secondWhiteLevel, secondExposureNs, iso, secondNoiseProfile)

RawHdr.merge(first, second, width, height, sensorX, sensorY, sensorCfa, 4, true).use { result ->
    val status = result.diagnostics.status()
    val row = FloatBuffer.allocate(result.width)
    result.copyRowsTo(row, 0, 1)
    row.flip()
    // Read remaining rows as needed and pass the Bayer data to the caller's pipeline.
}
```

`sensorCfa` describes the full sensor origin; `result.cropCfa` describes the cropped arrangement. `result.diagnostics` provides merge status, reference frame, alignment, clipping and stage timings. The result owns its data independently and must be closed. The example copies one row through the Java interface; the C ABI can expose a native read-only view for the result's lifetime. See the [Android integration guide](burstmerge-android/README.en.md) and [C ABI header](src/main/cpp/burstmerge/include/burstmerge_c.h).

## Performance and validation

On a Xiaomi 13 running Android 16, the HDR core processed two 4096×3072 RAW frames with four OpenMP threads. The static sample had a median of **313.2 ms**, P95 of **360.2 ms** and peak process RSS of **204.6 MiB**. A sample with local hand movement had a median of **353.8 ms**. Timing starts with both RAW16 frames in memory and ends at Float32 Bayer output. See the [validation notes](docs/VALIDATION.en.md) for methodology, quality coverage and limitations.

## License and provenance

The engine is provided under [AGPL-3.0](LICENSE), based on upstream commit `1f845f972b88b35b91333b5de364ff25e9de9600`. The original upstream license, copyright and file-level changes are retained in [vendor/burstmerge](vendor/burstmerge/UPSTREAM.en.md). Toolchain and optional test-tool licenses are listed in [THIRD_PARTY_LICENSES.en.md](THIRD_PARTY_LICENSES.en.md). When distributing a build, provide the corresponding source, build scripts and applicable notices.
