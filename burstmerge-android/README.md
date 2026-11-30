# BurstMerge Android HDR — RAW Integration

**简体中文** | [English](README.en.md)

本项目是 [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge) 的 Android 移植与精简，聚焦 CPU Bayer RAW HDR 对齐和融合。上游算法具有多帧融合基础；当前 Android 和 C 接口已完成双帧、固定 ISO 的接入与测试。开发者可参考上游流程，按需求在源码基础上扩展其他帧数并进行测试评估。

当前以实际快门时间较短的帧为参考，完成 Standard 局部配准与 Spatial 鲁棒融合。输入使用同一镜头、光学设置和裁切范围。输出为线性 Float32 Bayer，0 为黑，1 为参考帧标称白。保留负值和高光余量。配准失败时仍返回可读的短帧与回退原因。

## 噪声感知 HDR 融合

Spatial 融合结合噪声估计、帧间一致性和曝光权重。在可靠对齐的静态区域，融合多帧有机会降低部分随机噪声；移动、饱和或配准不可靠的区域可能减少比较帧贡献或回退至参考帧，效果随场景而变化。

当前引擎没有独立的后置多帧降噪模块，也没有单独的降噪开关。可选 `noiseProfile` 用于辅助融合的噪声估计；不传入时使用图像估计，并不会关闭噪声判断。`recoverHighlights` 控制 Bayer 高光恢复，与降噪开关无关。

## 构建

Android 10 起，arm64-v8a。准备 JDK 17 或 21、Android SDK 36、NDK `28.2.13676358`、CMake `3.22.1`。将 `ANDROID_HOME` 指向 SDK，或在此目录设置本地 `local.properties`。

从项目根目录运行。AAR 生成于 `burstmerge-android/build/outputs/aar/burstmerge-android-release.aar`。

```powershell
.\gradlew.bat -p burstmerge-android assembleRelease
```

追加 `-PburstmergeOpenmp=OFF` 可构建串行 AAR。纯 C++17 静态库从 `src/main/cpp/burstmerge` 构建。桌面不安装 OpenMP 时可使用串行模式。

```sh
cmake -S src/main/cpp/burstmerge -B build/core -DCMAKE_BUILD_TYPE=Release -DBURSTMERGE_OPENMP=OFF
cmake --build build/core
cmake -S src/test/cpp -B build/core-test -DCMAKE_BUILD_TYPE=Release -DBURSTMERGE_OPENMP=OFF
cmake --build build/core-test
ctest --test-dir build/core-test --output-on-failure
```

## Kotlin / Java 调用

将 AAR 加入应用依赖。构造两个 `RawHdr.Frame`，传入 DirectByteBuffer、行/像素步幅、裁切原点的四位置黑电平、白电平、实际曝光纳秒和 ISO。可另传同序的四组 `shot, read` 噪声参数。原始字节使用小端序，缓冲区 position 指向首个裁切像素，limit 包含最末像素。同步调用期间保有底层图像。

```kotlin
RawHdr.merge(first, second, width, height, sensorX, sensorY, RawHdr.Cfa.BGGR, 4, true).use { result ->
    val row = FloatBuffer.allocate(result.width)
    result.copyRowsTo(row, 0, 1)
    println(result.diagnostics.status())
}
```

CFA 参数对应完整传感器原点。输出 `cropCfa` 对应裁切后的左上角。结果可独立持有并在相机关闭后读取。用完调用 `close()`，重复关闭安全。可用 `diagnostics` 查询短帧索引、配准证据、状态、位移及阶段耗时。按需复制有效行。下游显影由调用方执行。

## C ABI

[burstmerge_c.h](../src/main/cpp/burstmerge/include/burstmerge_c.h) 定义 v1。通过 `bm_merge_v1` 获得拥有输出的句柄，`bm_output_view_v1` 获取只读 Float32 指针及元数据，`bm_destroy(&handle)` 释放并清空句柄。关闭后丢弃所有旧视图。输入始终在同步调用期间借用。

独立 AAR 附带 `libburstmerge_android.so`，导出 JNI 和 v1 C ABI。静态链接使用 `libburstmerge_core.a`。目前 Android 接口只接收两帧，C ABI 的 `frame_count` 也必须为 2。高光恢复使用的可选 R/G/B 系数只参与 Bayer 裁切恢复。

项目内构建可用 CMake 的 `add_subdirectory` 指向 `src/main/cpp/burstmerge` 并链接 `burstmerge_core`。使用交付的 ARM64 静态归档时，以 C++ 链接器链接，并传入所用 NDK 对应的 `-fopenmp -static-openmp`。共享库已包含所需运行时。

## 对应源码

```powershell
python tools/package_source.py build/outputs/source/burstmerge-engine-source.zip --engine --artifact burstmerge-android/build/outputs/aar/burstmerge-android-release.aar
```

源码包含本引擎、固定版上游、保留的 Dense/Frequency 源码、工具链声明、构建脚本和核心测试。发行宿主 APK 时同时保留构建该 APK 的宿主源码和配置。 [本引擎的第三方许可证](../THIRD_PARTY_LICENSES.md)
