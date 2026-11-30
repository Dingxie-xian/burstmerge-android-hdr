#pragma once

#include "burstmerge/internal/core/float_image.h"

#include <algorithm>
#include <array>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace burstmerge {

// Same clamped 5x5 window and row-major sum as BoxBlur, evaluated at the requested CFA cell.
class BayerBoxBlur5Row {
public:
    BayerBoxBlur5Row(const FloatImage& image, int y) : width_(static_cast<int>(image.width)) {
        const int lastY = static_cast<int>(image.height) - 1;
        for (int dy = 0; dy < 5; ++dy) {
            rows_[dy] = image.data.data() + size_t(std::clamp(y + dy - 2, 0, lastY)) * width_ * 4;
        }
    }

    void sample(int x, float* output) const {
#if defined(__aarch64__)
        float32x4_t sum = vdupq_n_f32(0.0f);
        if (x >= 2 && x < width_ - 2) {
            const auto left = size_t(x - 2) * 4;
            for (const auto* row : rows_) {
                const auto* pixel = row + left;
                sum = vaddq_f32(sum, vld1q_f32(pixel));
                sum = vaddq_f32(sum, vld1q_f32(pixel + 4));
                sum = vaddq_f32(sum, vld1q_f32(pixel + 8));
                sum = vaddq_f32(sum, vld1q_f32(pixel + 12));
                sum = vaddq_f32(sum, vld1q_f32(pixel + 16));
            }
        } else {
            size_t columns[5];
            for (int dx = 0; dx < 5; ++dx) columns[dx] = size_t(std::clamp(x + dx - 2, 0, width_ - 1)) * 4;
            for (const auto* row : rows_) {
                for (const auto col : columns) sum = vaddq_f32(sum, vld1q_f32(row + col));
            }
        }
        vst1q_f32(output, vdivq_f32(sum, vdupq_n_f32(25.0f)));
#else
        std::array<float, 4> sum{};
        for (const auto* row : rows_) {
            for (int dx = -2; dx <= 2; ++dx) {
                const auto* sample = row + size_t(std::clamp(x + dx, 0, width_ - 1)) * 4;
                for (int c = 0; c < 4; ++c) sum[c] += sample[c];
            }
        }
        for (int c = 0; c < 4; ++c) output[c] = sum[c] / 25.f;
#endif
    }

private:
    int width_;
    const float* rows_[5];
};

} // namespace burstmerge
