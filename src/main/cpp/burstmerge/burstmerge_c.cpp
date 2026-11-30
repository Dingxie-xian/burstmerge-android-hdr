#include "burstmerge_c.h"
#include "memory_merge.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

struct bm_result {
    flash::burst::MergedBayer bayer;
};

namespace {
using namespace flash::burst;

RawFrameView toCore(const bm_frame_v1& input) {
    RawFrameView frame{{input.data, input.bytes, input.row_stride, input.pixel_stride,
        {input.black[0], input.black[1], input.black[2], input.black[3]},
        input.white, input.exposure_ns, input.iso}, {}};
    if (input.noise_profile) {
        frame.noise.emplace();
        for (size_t i = 0; i < frame.noise->size(); ++i) {
            (*frame.noise)[i] = {input.noise_profile[2 * i], input.noise_profile[2 * i + 1]};
        }
    }
    if (input.highlight_rgb) std::copy_n(input.highlight_rgb, 3, frame.colorGains.begin());
    return frame;
}

static_assert(int(MergeStatus::Merged) == BM_MERGED);
static_assert(int(MergeStatus::InsufficientOverlap) == BM_INSUFFICIENT_OVERLAP);
static_assert(int(MergeStatus::InsufficientDetail) == BM_INSUFFICIENT_DETAIL);
static_assert(int(MergeStatus::LowCorrelation) == BM_LOW_CORRELATION);
static_assert(int(MergeStatus::AmbiguousMatch) == BM_AMBIGUOUS_MATCH);
static_assert(int(MergeStatus::IncoherentField) == BM_INCOHERENT_FIELD);
static_assert(int(MergeStatus::NoConsistentPixels) == BM_NO_CONSISTENT_PIXELS);
static_assert(int(MergeStage::Count) == BM_STAGE_COUNT);
} // namespace

uint32_t bm_abi_version(void) {
    return BM_ABI_VERSION;
}

bm_error bm_merge_v1(const bm_frame_v1* frames, size_t frame_count, const bm_geometry_v1* geometry,
                     const bm_options_v1* options, bm_result** result) {
    if (frame_count != 2) return BM_UNSUPPORTED_FRAME_COUNT;
    if (!frames || !geometry || !result || *result) return BM_INVALID_ARGUMENT;
    try {
        const auto& g = *geometry;
        const BayerGeometry raster{g.width, g.height, g.sensor_x, g.sensor_y,
            {g.sensor_cfa[0], g.sensor_cfa[1], g.sensor_cfa[2], g.sensor_cfa[3]}};
        MergeOptions config;
        if (options) {
            if (options->recover_highlights != 0 && options->recover_highlights != 1) return BM_INVALID_ARGUMENT;
            config.maxThreads = options->max_threads;
            config.recoverHighlights = options->recover_highlights != 0;
        }
        auto bayer = mergeRawPair({toCore(frames[0]), toCore(frames[1])}, raster, config);
        auto owned = std::make_unique<bm_result>(bm_result{std::move(bayer)});
        *result = owned.release();
        return BM_OK;
    } catch (const std::invalid_argument&) {
        return BM_INVALID_ARGUMENT;
    } catch (const std::bad_alloc&) {
        return BM_OUT_OF_MEMORY;
    } catch (...) {
        return BM_INTERNAL_ERROR;
    }
}

bm_error bm_output_view_v1(const bm_result* result, bm_output_v1* output) {
    if (!result || !output) return BM_INVALID_ARGUMENT;
    const auto& b = result->bayer;
    const auto& g = b.geometry;
    const auto cfa = g.cropCfa();
    const auto& d = b.diagnostics;
    const auto& e = d.evidence;
    *output = {
        b.samples.data(), b.samples.size(), g.width, g.height, g.sensorX, g.sensorY,
        {cfa[0], cfa[1], cfa[2], cfa[3]}, b.referenceIndex, b.referenceExposureNs, b.iso,
        static_cast<bm_status>(d.status), d.contributingCells, d.outsideCells, d.clippedCells,
        {d.saturated[0], d.saturated[1]}, d.globalX, d.globalY, d.tilesX, d.tilesY,
        e.texturedTiles, e.reliableTiles, e.globalOverlap, e.globalCorrelation, e.localOverlap,
        e.coherentNeighbors, d.minSample, d.maxSample, {},
    };
    std::copy(d.ms.begin(), d.ms.end(), output->stage_ms);
    return BM_OK;
}

void bm_destroy(bm_result** result) {
    if (!result) return;
    delete *result;
    *result = nullptr;
}
