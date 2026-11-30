# Validation Notes

**English** | [简体中文](VALIDATION.md)

The results below are from the phase-three acceptance tests with fixed inputs on a Xiaomi 13 running Android 16, at 4096×3072 with four OpenMP threads. Total time starts with both RAW16 frames already in memory and ends with an independently owned Float32 Bayer result. The screen was awake, the system reported thermal status 0, and battery temperature was 27.2 °C. RSS includes inputs, output, temporary buffers and the test process runtime.

| Scene | Measured runs | Total median / P95 | Peak RSS | Status |
| --- | ---: | ---: | ---: | --- |
| Real static, high contrast | 24 | 313.2 / 360.2 ms | 204.6 MiB | Merged |
| Real local hand movement | 20 | 353.8 / 378.5 ms | 204.5 MiB | Merged |
| Real very dark, low texture | 20 | 230.8 / 238.5 ms | 189.5 MiB | Low correlation; short-exposure fallback |

Each group had three additional warm-up runs. The static sample was measured in four groups; the motion and dark samples in two groups each. P95 uses the nearest-rank method. Individual stage medians cannot be added to obtain the total median. Results depend on the device, temperature and scene.

Tests cover RAW buffer position and limit, row and pixel strides, per-site black levels, all four standard Bayer patterns, odd dimensions, different exposure orders, saturation footprints and result lifetime. For the static sample, the desktop versus ARM64 Bayer maximum absolute difference was `5.66e-7`, with mean absolute difference `2.17e-9`. For the hand-motion sample, they were `8.94e-8` and `4.58e-10`, respectively.

Real RAW samples were used for strong highlight clipping, slight displacement and an OIS-on scene. Foliage, flowing water and large occlusions currently have synthetic coverage; further real-scene validation is needed. In the synthetic large-occlusion sample, residual error remained in revealed background regions. Low-texture fallback retains the short exposure's own noise. The fixed real RAW inputs are not included in this repository, so the measurements cannot be reproduced from the repository alone. The included C++ and Android interface tests can be run independently.
