# BurstMerge 原始来源和 Android 改动

- 上游 [HeMu32/BurstMerge](https://github.com/HeMu32/BurstMerge)，固定提交 [`1f845f972b88b35b91333b5de364ff25e9de9600`](https://github.com/HeMu32/BurstMerge/tree/1f845f972b88b35b91333b5de364ff25e9de9600)。
- [原始 AGPL-3.0 许可证](LICENSE)按字节保留，SHA-256 为 `8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef`。各文件中的版权、来源和第三方归属说明随原文件保留。
- 本目录移入 `libburstmerge/include` 和用于 CPU 配准、融合、浮点图像及相机入口参考的 `src` 文件。Dense 和 Frequency 文件按上游内容保留，第三阶段生产目标只构建 Standard 与 Spatial。

下表记录 2026-11-21 的 Android 移植对上游文件的改动。与本表无关的已引入上游源码保持原样。

| 上游文件（相对于 `libburstmerge`） | 改动 |
| --- | --- |
| `src/align/align.cpp` | 添加 `BURSTMERGE_NO_FREQUENCY` 构建开关和禁用分支的错误。Standard 的金字塔全局搜索和对 `RefineTileField` 的调用保留。 |
| `src/align/align_warp.cpp`、`include/burstmerge/internal/align/align.h` | 新增可选 Bayer 饱和及越界足迹。按同一组四个 tile 位移采样源数据和标志，保留上游插值权重。 |
| `src/core/float_image.cpp` | ARM64 对半分辨率四位置的 5×5 box blur 同时计算四个浮点通道，沿用原边界钳位和累加顺序。其他输入走原实现。 |
| `src/core/pipeline_frame.cpp`、`include/burstmerge/internal/core/pipeline_frame.h` | 给 Bayer 高光恢复提供不依赖 `RawMetadata` 的入口。允许噪声估计复用已算过的同一张模糊图，并固定不同并行分块的抽样行相位。 |
| `src/core/task_executor.cpp`、`include/burstmerge/internal/core/task_executor.h` | 增加调用线程的 OpenMP 并行度上限。并行组按实际任务数分配线程。 |
| `src/merge/spatial.cpp`、`include/burstmerge/internal/merge/spatial.h` | 原来的鲁棒权重、高光一致性、色度抑制、曝光倍率和裁切门保留。追加可选的相机足迹拒绝掩码、参考模糊图复用和实际融合格点数，多通道跳过原先未读取的单通道 guide，允许直接写回参考缓冲。 |

[Android 适配](../../src/main/cpp/burstmerge)放在上游目录之外。`raw_input.cpp` 直接按步幅读 RAW16。`memory_merge.cpp` 按上游两帧流程编排和复用算法，提供固定 ISO 的实际快门比例、逐 CFA 黑白电平和 Camera2 噪声输入。核心不需要 Adobe DNG SDK 或 PocketFFT，因此上游文件入口和频域实现不纳入此阶段构建。

第三阶段 3B 在 `src/align/align.cpp` 加入 `BURSTMERGE_NO_DENSE`。Standard 继续引用共享的 `align_common`、`align_pyramid` 和 `align_standard`。在 `src/core/task_executor.cpp` 对 OpenMP 的头文件与运行时调用增加条件编译，串行构建保持相同分块算法。第三阶段 3A 的匹配置信和回退在 Android 适配层实现。

第三阶段 3C 为 `align_common.{h,cpp}` 的 Standard SAD 增加已知最优分数上界和连续单通道 tile 路径。在 `align.cpp` 与 `align_standard.cpp` 的 argmin 中传入上界，保持候选顺序及胜出分数。边界 tile 和其他模式保留原方法。`align_pyramid.{h,cpp}` 与 `align.{h,cpp}` 新增移动引导图和接收两组已构建金字塔的入口。原金字塔级数、模糊、采样坐标和局部传播顺序不变。

第三阶段 3D 从 `float_image.cpp` 抽出 5×5 四位置滤波的行采样逻辑到新增的 `internal/core/bayer_box_blur.h`。原边界钳位、加载顺序和除以 25 的运算继续使用。`spatial.{h,cpp}` 对单比较帧的 Standard 四位置路径提供按需计算同一模糊值的选项。多比较帧和其他算法保留整图模糊路径。
