#ifndef FLASH_BURSTMERGE_C_H
#define FLASH_BURSTMERGE_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#define BM_API __attribute__((visibility("default")))
#else
#define BM_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define BM_ABI_VERSION 1

typedef int32_t bm_error;
enum {
    BM_OK = 0,
    BM_INVALID_ARGUMENT = 1,
    BM_UNSUPPORTED_FRAME_COUNT = 2,
    BM_OUT_OF_MEMORY = 3,
    BM_INTERNAL_ERROR = 4
};

typedef int32_t bm_status;
enum {
    BM_MERGED = 0,
    BM_INSUFFICIENT_OVERLAP = 1,
    BM_INSUFFICIENT_DETAIL = 2,
    BM_LOW_CORRELATION = 3,
    BM_AMBIGUOUS_MATCH = 4,
    BM_INCOHERENT_FIELD = 5,
    BM_NO_CONSISTENT_PIXELS = 6
};

typedef struct bm_geometry_v1 {
    int32_t width, height;
    int32_t sensor_x, sensor_y;
    int32_t sensor_cfa[4]; /* Row-major full sensor origin: R=0, G=1, B=2. */
} bm_geometry_v1;

typedef struct bm_frame_v1 {
    const uint8_t* data; /* First pixel of crop, unsigned little-endian RAW16. */
    size_t bytes;
    int32_t row_stride, pixel_stride;
    float black[4]; /* Row-major crop origin. */
    int32_t white;
    int64_t exposure_ns;
    int32_t iso;
    const double* noise_profile; /* Optional 8 values: shot, read for each crop site. */
    const float* highlight_rgb; /* Optional 3 ratios for Bayer highlight recovery only. */
} bm_frame_v1;

typedef struct bm_options_v1 {
    int32_t max_threads; /* 1 to 6; default options use 4. */
    int32_t recover_highlights; /* 0 or 1. */
} bm_options_v1;

enum {
    BM_STAGE_UNPACK, BM_STAGE_HIGHLIGHTS, BM_STAGE_ALIGNMENT, BM_STAGE_WARP,
    BM_STAGE_NOISE, BM_STAGE_SPATIAL, BM_STAGE_BAYER, BM_STAGE_COUNT
};

typedef struct bm_output_v1 {
    const float* samples; /* Tightly packed sensor order. 0=black, 1=reference nominal white. */
    size_t sample_count;
    int32_t width, height, sensor_x, sensor_y;
    int32_t crop_cfa[4];
    int32_t reference_index;
    int64_t reference_exposure_ns;
    int32_t iso;
    bm_status status;
    uint32_t contributing_cells, outside_cells, clipped_cells, saturated[2];
    int32_t shift_x, shift_y; /* CFA cells, positive shift samples at x - shift. */
    uint32_t tiles_x, tiles_y, textured_tiles, reliable_tiles;
    float global_overlap, global_correlation, local_overlap, coherent_neighbors;
    float min_sample, max_sample;
    double stage_ms[BM_STAGE_COUNT];
} bm_output_v1;

typedef struct bm_result bm_result;

BM_API uint32_t bm_abi_version(void);
/* Synchronous; inputs and metadata are borrowed until return. Currently frame_count must equal 2.
 * Options may be NULL for default settings. Initialize *result to NULL. A usable short-exposure
 * fallback returns BM_OK with an explicit status. */
BM_API bm_error bm_merge_v1(const bm_frame_v1* frames, size_t frame_count, const bm_geometry_v1* geometry,
                           const bm_options_v1* options, bm_result** result);
/* The sample pointer remains valid until the owning result is destroyed. */
BM_API bm_error bm_output_view_v1(const bm_result* result, bm_output_v1* output);
/* Releases and clears *result. An empty slot and repeated calls using that slot are valid. */
BM_API void bm_destroy(bm_result** result);

#ifdef __cplusplus
}
#endif

#undef BM_API
#endif
