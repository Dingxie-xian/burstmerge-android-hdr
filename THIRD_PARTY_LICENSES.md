# 第三方组件与许可证

下列清单对应此独立 RAW HDR 引擎。版权声明及原始许可文本按组件保留。

| 组件 | 版本和许可证 | 使用范围 |
| --- | --- | --- |
| BurstMerge | [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge/tree/1f845f972b88b35b91333b5de364ff25e9de9600)，固定提交 `1f845f972b88b35b91333b5de364ff25e9de9600`，[AGPL-3.0 原始许可](vendor/burstmerge/LICENSE) | CPU 的 Standard 局部配准、Warp 和 Spatial 融合等。原始来源及逐文件修改见 [UPSTREAM.md](vendor/burstmerge/UPSTREAM.md)。源码树保留已引入的 Dense 和 Frequency 文件。 |
| Android NDK / LLVM 运行库 | Android NDK r28c `28.2.13676358`，许可见 [NOTICE](vendor/android-ndk-r28c/NOTICE) 和 [NOTICE.toolchain](vendor/android-ndk-r28c/NOTICE.toolchain) | Android 默认构建使用该版本 NDK 的 C++ 运行库和静态 OpenMP。串行构建可关闭 OpenMP。 |
| Gradle Wrapper | [Gradle 8.13](https://github.com/gradle/gradle/tree/073314332697ba45c16c0a0ce1891fa6794179ff)，Apache-2.0 | 仓库包含 Gradle Wrapper，构建时获取对应 Gradle 发行包。 |
| Android Gradle Plugin | [AGP 8.11.1](https://android.googlesource.com/platform/tools/base/)，Apache-2.0 | 构建时解析 Google Maven 构件。 |
| CMake | [CMake 3.22.1](https://github.com/Kitware/CMake/tree/v3.22.1)，BSD-3-Clause | 构建工具，按原发行版使用。 |

可选的 DNG 测试数据准备脚本使用 [rawpy](https://github.com/letmaik/rawpy/tree/326494be83cb721d641579c1c68e6a2a0ba04e14) 0.27.0（MIT，发行包包含 LibRaw 及其许可）、[tifffile](https://github.com/cgohlke/tifffile/tree/83b0db69fe458ccb0b4ea6f4f2053329127422b8) 2026.6.1（BSD-3-Clause）和 [NumPy](https://github.com/numpy/numpy/tree/b832a09cf2a169c833dd2371e7c07aa00b293242) 2.4.6（BSD-3-Clause，发行包可能带有其他依赖声明）。这些由测试环境单独安装，使用时保留各发行包自带的许可。核心与 Android AAR 的生产运行不使用 Python。

独立引擎的新增适配代码以本仓库的 [AGPL-3.0](LICENSE) 提供。上游代码、工具链和第三方组件继续遵循各自的原始许可与版权声明。
