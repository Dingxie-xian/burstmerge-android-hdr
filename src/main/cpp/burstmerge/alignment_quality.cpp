#include "alignment_quality.h"

#include "burstmerge/internal/align/align.h"
#include "burstmerge/internal/core/task_executor.h"

#include <algorithm>
#include <cmath>

namespace flash::burst {
namespace {

using burstmerge::FloatImage;

constexpr float kMinimumOverlap = 0.55f;
constexpr float kMinimumCorrelation = 0.60f;
constexpr float kMinimumPeakGap = 0.06f;
constexpr float kMinimumCoherence = 0.65f;
constexpr int kTextureSamples = 8;
constexpr int kStencilSize = 4;

struct Region {
    int left;
    int top;
    int right;
    int bottom;
};

struct Gradients {
    float x;
    float y;
};

struct Match {
    double refPower = 0.0;
    double cmpPower = 0.0;
    double cross = 0.0;
    int count = 0;

    void add(Gradients a, Gradients b) {
        refPower += a.x * a.x + a.y * a.y;
        cmpPower += b.x * b.x + b.y * b.y;
        cross += a.x * b.x + a.y * b.y;
        ++count;
    }

    bool textured(float gradientFloor) const {
        const double floor = count * double(gradientFloor) * gradientFloor;
        return count >= kTextureSamples && refPower > floor && cmpPower > floor;
    }

    float correlation() const {
        if (refPower <= 0.0 || cmpPower <= 0.0) return 0.f;
        return std::clamp(static_cast<float>(cross / std::sqrt(refPower * cmpPower)), 0.f, 1.f);
    }
};

struct TileEvidence {
    Match global;
    bool textured = false;
    bool correlated = false;
    bool reliable = false;
    size_t area = 0;
    size_t overlap = 0;
};

size_t overlapArea(Region tile, int dx, int dy, int width, int height) {
    const int across = std::min(tile.right, width + dx) - std::max(tile.left, dx);
    const int down = std::min(tile.bottom, height + dy) - std::max(tile.top, dy);
    return size_t(std::max(0, across)) * std::max(0, down);
}

float box2(const float* pixels, int width) {
    return (pixels[0] + pixels[1]) + (pixels[width] + pixels[width + 1]);
}

Gradients gradients(const float* pixels, int width) {
    const float a = box2(pixels, width);
    const float b = box2(pixels + 2, width);
    const float c = box2(pixels + 2 * width, width);
    const float d = box2(pixels + 2 * width + 2, width);
    return {((b - a) + (d - c)) * 0.25f, ((c - a) + (d - b)) * 0.25f};
}

bool clippedStencil(const uint8_t* mask, int width) {
    uint8_t clipped = 0;
    for (int y = 0; y < kStencilSize; ++y) {
        const auto* row = mask + y * width;
        clipped |= row[0] | row[1] | row[2] | row[3];
    }
    return clipped != 0;
}

// Signed gradients between 2x2 means suppress independent read noise and remove
// offsets. Unlike SAD, this measures shared structure and has a sensor-independent scale.
Match measure(const FloatImage& ref, const FloatImage& cmp, Region tile, int dx, int dy,
              const uint8_t* nearWhite, float clip, int step) {
    Match out;
    const int width = static_cast<int>(ref.width);
    const int height = static_cast<int>(ref.height);
    for (int y = tile.top; y + kStencilSize <= tile.bottom; y += step) {
        const int sy = y - dy;
        if (sy < 0 || sy + kStencilSize > height) continue;
        const auto* r = ref.data.data() + size_t(y) * width;
        const auto* c = cmp.data.data() + size_t(sy) * width;
        const auto* mask = nearWhite ? nearWhite + size_t(sy) * width : nullptr;
        for (int x = tile.left; x + kStencilSize <= tile.right; x += step) {
            const int sx = x - dx;
            if (sx < 0 || sx + kStencilSize > width) continue;
            if (mask ? clippedStencil(mask + sx, width) : c[sx] >= clip) continue;
            out.add(gradients(r + x, width), gradients(c + sx, width));
        }
    }
    return out;
}

bool hasDistinctPeak(const FloatImage& ref, const FloatImage& cmp, Region tile, int dx, int dy,
                     const uint8_t* nearWhite, float clip, int step, const Match& match,
                     float gradientFloor) {
    // Check both axes beyond the peak neighborhood. Flat ramps and repeating structures
    // can have high correlation at several offsets; they cannot establish frame motion.
    const float bound = match.correlation() - kMinimumPeakGap;
    constexpr std::array<std::array<int, 2>, 8> offsets{{
        {-4, 0}, {4, 0}, {0, -4}, {0, 4}, {-8, 0}, {8, 0}, {0, -8}, {0, 8},
    }};
    for (const auto& offset : offsets) {
        const auto rival = measure(ref, cmp, tile, dx + offset[0], dy + offset[1], nearWhite, clip, step);
        if (rival.count * 3 >= match.count * 2 && rival.textured(gradientFloor) &&
            rival.correlation() > bound) return false;
    }
    return true;
}

} // namespace

MergeStatus assessAlignment(const FloatImage& reference, const FloatImage& comparison,
                            const burstmerge::AlignmentResult& field, const uint8_t* nearWhite,
                            float range, float comparisonScale, AlignmentEvidence& evidence) {
    const int width = static_cast<int>(reference.width);
    const int height = static_cast<int>(reference.height);
    const size_t tiles = field.tile_shift_x.size();
    const int tileSize = field.tile_size;
    const int step = std::max(kStencilSize, tileSize / 4);
    // Relative threshold in black-subtracted short-exposure units, independent of bit depth.
    const float gradientFloor = range * 0.0006f;
    const float clip = range * comparisonScale * 0.98f;
    const size_t imageArea = size_t(width) * height;
    evidence.globalOverlap = float(overlapArea({0, 0, width, height}, field.shift_x, field.shift_y, width, height))
                           / imageArea;
    if (tiles == 0) return MergeStatus::InsufficientDetail;

    evidence.tileCorrelation.resize(tiles);
    evidence.tileOverlap.resize(tiles);
    evidence.tileReliable.resize(tiles);
    std::vector<TileEvidence> scores(tiles);
    burstmerge::ParallelFor(tiles, 16, [&](size_t first, size_t end) {
        for (size_t i = first; i < end; ++i) {
            const int left = int(i % field.tiles_x) * tileSize;
            const int top = int(i / field.tiles_x) * tileSize;
            const Region tile{left, top, std::min(left + tileSize, width), std::min(top + tileSize, height)};
            auto& score = scores[i];
            const int dx = field.tile_shift_x[i];
            const int dy = field.tile_shift_y[i];
            score.area = size_t(tile.right - tile.left) * (tile.bottom - tile.top);
            score.overlap = overlapArea(tile, dx, dy, width, height);
            evidence.tileOverlap[i] = float(score.overlap) / score.area;
            const auto local = measure(reference, comparison, tile, dx, dy, nearWhite, clip, step);
            score.global = dx == field.shift_x && dy == field.shift_y ? local :
                measure(reference, comparison, tile, field.shift_x, field.shift_y, nearWhite, clip, step);
            score.textured = local.textured(gradientFloor);
            evidence.tileCorrelation[i] = score.textured ? local.correlation() : 0.f;
            score.correlated = score.textured && evidence.tileCorrelation[i] >= kMinimumCorrelation;
            score.reliable = score.correlated && evidence.tileOverlap[i] >= kMinimumOverlap &&
                hasDistinctPeak(reference, comparison, tile, dx, dy, nearWhite, clip, step, local, gradientFloor);
            evidence.tileReliable[i] = score.reliable;
        }
    }, "align_verify");

    Match pooledGlobal;
    size_t overlap = 0;
    size_t texturedArea = 0, correlatedArea = 0, reliableArea = 0;
    size_t neighborPairs = 0, coherentPairs = 0;
    const auto countNeighbor = [&](size_t i, size_t neighbor) {
        if (!scores[neighbor].reliable) return;
        ++neighborPairs;
        if (std::abs(field.tile_shift_x[i] - field.tile_shift_x[neighbor]) <= 4 &&
            std::abs(field.tile_shift_y[i] - field.tile_shift_y[neighbor]) <= 4) ++coherentPairs;
    };
    for (size_t i = 0; i < tiles; ++i) {
        const auto& score = scores[i];
        overlap += score.overlap;
        pooledGlobal.refPower += score.global.refPower;
        pooledGlobal.cmpPower += score.global.cmpPower;
        pooledGlobal.cross += score.global.cross;
        if (score.textured) {
            ++evidence.texturedTiles;
            texturedArea += score.area;
        }
        if (score.correlated) correlatedArea += score.area;
        if (score.reliable) {
            ++evidence.reliableTiles;
            reliableArea += score.area;
            if (i % field.tiles_x != 0) countNeighbor(i, i - 1);
            if (i >= field.tiles_x) countNeighbor(i, i - field.tiles_x);
        }
    }
    evidence.globalCorrelation = pooledGlobal.correlation();
    evidence.localOverlap = float(overlap) / imageArea;
    evidence.coherentNeighbors = neighborPairs ? float(coherentPairs) / neighborPairs : 0.f;
    const size_t requiredSupport = std::max((imageArea + 9) / 10, (texturedArea + 6) / 7);
    if (evidence.localOverlap < kMinimumOverlap) return MergeStatus::InsufficientOverlap;
    if (texturedArea < requiredSupport) return MergeStatus::InsufficientDetail;
    if (correlatedArea < requiredSupport) return MergeStatus::LowCorrelation;
    if (reliableArea < requiredSupport) return MergeStatus::AmbiguousMatch;
    if (tiles > 4 && (neighborPairs < std::max(1u, evidence.reliableTiles / 4) ||
                      evidence.coherentNeighbors < kMinimumCoherence)) return MergeStatus::IncoherentField;
    return MergeStatus::Merged;
}

} // namespace flash::burst
