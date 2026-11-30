#pragma once

#include "memory_merge.h"

namespace burstmerge {
struct FloatImage;
struct AlignmentResult;
}

namespace flash::burst {

MergeStatus assessAlignment(const burstmerge::FloatImage& reference, const burstmerge::FloatImage& comparison,
                            const burstmerge::AlignmentResult& field, const uint8_t* nearWhite,
                            float range, float comparisonScale, AlignmentEvidence& evidence);

} // namespace flash::burst
