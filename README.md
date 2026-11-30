# BurstMerge Android RAW HDR Core

本项目是 [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge) 的 Android 移植与精简，专注于不同曝光的多帧 Bayer RAW 对齐和 HDR 融合。项目将相关能力整理为独立的 C++17 核心和 Android 接口，便于接入其他 RAW 处理流程。

核心基于上游固定版本 `1f845f972b88b35b91333b5de364ff25e9de9600`，保留 Standard 局部 tile 细化与 Spatial Robust Merge。Android 适配支持四位置 CFA、逐位置黑电平、曝光时间、传感器噪声参数和裁切足迹。配准证据不足时返回短曝光结果与明确状态。

**当前实现范围：** Android 和 C 接口目前只接受两张不同曝光、相同 ISO 的 RAW16；三帧及以上的自定义帧数尚未接入或验证。项目的多帧方向不限于双帧，扩展帧数需要完成接口、配准、融合和测试适配。

```text
两帧 RAW16 + 采集元数据（当前版本）
    → 解包、校准与四位置 CFA 分离
    → 可选 Bayer 高光恢复
    → 局部配准与可信度检查
    → 噪声估计、裁切判断和 Spatial 鲁棒融合
    → Float32 Bayer + 参考曝光信息及处理状态
```

输入支持四种标准 Bayer 排列、裁切偏移及不同的行/像素步幅。输出以传感器方向紧密排列，0 表示黑电平，1 表示短曝光的标称白电平，并保留负值和高光余量。当前默认使用 4 个 CPU 线程。拍摄控制和后续显影由调用方负责。

## 构建

需要 JDK 17 或 21、Android SDK 36、NDK `28.2.13676358`、CMake `3.22.1`，并设置 `ANDROID_HOME` 或本地 `local.properties`。最低支持 Android 10（API 29），当前 AAR 包含 arm64-v8a。

```powershell
.\gradlew.bat -p burstmerge-android assembleRelease
```

Linux 或 macOS 使用 `./gradlew -p burstmerge-android assembleRelease`。产物位于 `burstmerge-android/build/outputs/aar/burstmerge-android-release.aar`。添加 `-PburstmergeOpenmp=OFF` 可构建串行版本。AAR 包含项目许可证和使用到的 NDK 许可声明。

桌面 C++ 测试可通过以下命令运行。若系统没有 OpenMP，改用 `-DBURSTMERGE_OPENMP=OFF`。

```sh
cmake -S src/test/cpp -B build/core-test -DCMAKE_BUILD_TYPE=Release
cmake --build build/core-test
ctest --test-dir build/core-test --output-on-failure
```

## 接口

Java / Kotlin 通过 `app.flash.burstmerge.RawHdr` 调用。每帧传入 DirectByteBuffer、步幅、裁切原点的四位置黑电平、白电平、实际曝光时间和 ISO，也可传入传感器噪声参数。同步调用期间需要保持相机图像有效。缓冲区 position 指向裁切区域第一个像素，limit 需要覆盖最后一个有效像素。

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
    // 按需读取其余行并交给调用方的 Bayer 显影流程。
}
```

`sensorCfa` 表示完整传感器原点的 CFA 排列，`result.cropCfa` 表示裁切后的排列。`result.diagnostics` 提供融合状态、参考帧、配准、裁切与分段耗时。结果独立持有，读取结束后关闭。上例通过 Java 接口复制一行，C ABI 可在结果生命周期内读取原生只读视图。详细说明见 [Android 接口](burstmerge-android/README.md) 和 [C ABI 头文件](src/main/cpp/burstmerge/include/burstmerge_c.h)。

## 测试记录

在小米 13 / Android 16 上，对 4096×3072 双帧 RAW 使用 4 个 OpenMP 线程运行 HDR Core，静态样本总耗时中位数为 **313.2 ms**，P95 为 **360.2 ms**，峰值进程 RSS 为 **204.6 MiB**。手部局部移动样本的中位数为 **353.8 ms**。计时从已载入内存的两帧 RAW16 开始，到 Float32 Bayer 输出结束。测试方法、质量覆盖及限制见 [验证记录](docs/VALIDATION.md)。

## 许可证和来源

本引擎按 [AGPL-3.0](LICENSE) 提供。上游原始许可、版权与文件级修改记录保留在 [vendor/burstmerge](vendor/burstmerge/UPSTREAM.md)。工具链及可选测试工具的许可证见 [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)。发行构建产物时应同时提供对应版本的源码、构建脚本和适用声明。
