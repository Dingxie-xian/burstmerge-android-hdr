#include "burstmerge_c.h"

#include <stdio.h>
#include <string.h>

static int fail(const char* message) {
    fputs(message, stderr);
    fputc('\n', stderr);
    return 1;
}

int main(void) {
    uint8_t raw[2][32] = {{0}};
    for (size_t i = 0; i < 15; ++i) {
        raw[0][2 * i] = 0;
        raw[0][2 * i + 1] = 4;
        raw[1][2 * i] = (uint8_t)(50 + 10 * i);
    }
    const bm_geometry_v1 geometry = {5, 3, 1, 0, {0, 1, 1, 2}};
    const bm_frame_v1 frames[2] = {
        {raw[0], 30, 10, 2, {64, 70, 80, 90}, 1024, 12000000, 800, NULL, NULL},
        {raw[1], 30, 10, 2, {60, 70, 80, 90}, 1024,  6000000, 800, NULL, NULL},
    };
    bm_result* result = NULL;
    bm_output_v1 view;
    if (bm_abi_version() != BM_ABI_VERSION ||
        bm_merge_v1(frames, 1, &geometry, NULL, &result) != BM_UNSUPPORTED_FRAME_COUNT ||
        bm_merge_v1(frames, 3, &geometry, NULL, &result) != BM_UNSUPPORTED_FRAME_COUNT ||
        bm_output_view_v1(result, &view) != BM_INVALID_ARGUMENT) return fail("C ABI validation failed.");
    if (bm_merge_v1(frames, 2, &geometry, NULL, &result) != BM_OK ||
        bm_output_view_v1(result, &view) != BM_OK) return fail("Cannot merge a C ABI bracket.");
    const int32_t crop_cfa[4] = {1, 0, 2, 1};
    if (view.sample_count != 15 || view.reference_index != 1 || view.reference_exposure_ns != 6000000 ||
        view.iso != 800 || view.width != 5 || view.height != 3 || view.sensor_x != 1 ||
        memcmp(view.crop_cfa, crop_cfa, sizeof(crop_cfa)) || view.status != BM_INSUFFICIENT_DETAIL ||
        view.contributing_cells != 0 || view.min_sample >= 0.f) {
        bm_destroy(&result);
        return fail("C ABI returned unexpected calibration or status.");
    }
    const float first = view.samples[0];
    memset(raw, 0xFF, sizeof(raw));
    if (view.samples[0] != first ||
        bm_merge_v1(frames, 2, &geometry, NULL, &result) != BM_INVALID_ARGUMENT) {
        bm_destroy(&result);
        return fail("The result aliased input memory or a live slot was overwritten.");
    }
    bm_destroy(&result);
    bm_destroy(&result);
    bm_destroy(NULL);
    if (result || bm_output_view_v1(result, &view) != BM_INVALID_ARGUMENT) return fail("C result remained live.");
    puts("C ABI v1: input validation, borrowed RAW16, owned Bayer, status and repeated release passed.");
    return 0;
}
