# Third-Party Components and Licenses

**English** | [简体中文](THIRD_PARTY_LICENSES.md)

This inventory applies to the standalone RAW HDR engine. Copyright notices and original license texts are retained with their components.

| Component | Version and license | Use |
| --- | --- | --- |
| BurstMerge | [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge/tree/1f845f972b88b35b91333b5de364ff25e9de9600), pinned commit `1f845f972b88b35b91333b5de364ff25e9de9600`, [original AGPL-3.0 license](vendor/burstmerge/LICENSE) | CPU Standard local alignment, warp and Spatial merging. See [provenance and file-level changes](vendor/burstmerge/UPSTREAM.en.md). The source tree retains the included Dense and Frequency files. |
| Android NDK / LLVM runtimes | Android NDK r28c `28.2.13676358`; see [NOTICE](vendor/android-ndk-r28c/NOTICE) and [NOTICE.toolchain](vendor/android-ndk-r28c/NOTICE.toolchain) | The default Android build uses this NDK's C++ runtime and static OpenMP. OpenMP can be disabled for a serial build. |
| Gradle Wrapper | [Gradle 8.13](https://github.com/gradle/gradle/tree/073314332697ba45c16c0a0ce1891fa6794179ff), Apache-2.0 | The repository includes the wrapper, which obtains the corresponding Gradle distribution for builds. |
| Android Gradle Plugin | [AGP 8.11.1](https://android.googlesource.com/platform/tools/base/), Apache-2.0 | Resolved from Google Maven during builds. |
| CMake | [CMake 3.22.1](https://github.com/Kitware/CMake/tree/v3.22.1), BSD-3-Clause | Build tool used as distributed. |

The optional DNG test-data preparation script uses [rawpy](https://github.com/letmaik/rawpy/tree/326494be83cb721d641579c1c68e6a2a0ba04e14) 0.27.0 (MIT; distributions include LibRaw and its licenses), [tifffile](https://github.com/cgohlke/tifffile/tree/83b0db69fe458ccb0b4ea6f4f2053329127422b8) 2026.6.1 (BSD-3-Clause), and [NumPy](https://github.com/numpy/numpy/tree/b832a09cf2a169c833dd2371e7c07aa00b293242) 2.4.6 (BSD-3-Clause; distributions may include additional dependency notices). These are installed separately in the test environment; retain their distribution notices when using them. Production use of the core and Android AAR does not require Python.

New adaptation code in the standalone engine is provided under this repository's [AGPL-3.0](LICENSE). Upstream code, toolchains and other third-party components remain subject to their original licenses and copyright notices.
