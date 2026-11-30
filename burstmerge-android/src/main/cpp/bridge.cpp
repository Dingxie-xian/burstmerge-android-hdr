#include "burstmerge_c.h"
#include "jni/raw_buffer.h"

#include <algorithm>
#include <array>
#include <memory>

namespace {
using namespace flash::jni;

constexpr jsize kReportValues = 19 + BM_STAGE_COUNT;
constexpr int kSensorPatterns[4][4]{{0, 1, 1, 2}, {1, 0, 2, 1}, {1, 2, 0, 1}, {2, 1, 1, 0}};

struct FrameStorage {
    bm_frame_v1 frame{};
    std::array<double, 8> noise{};
    std::array<float, 3> gains{};

    void read(JNIEnv& env, jobject source, jclass type) {
        const auto get = [&](const char* name, const char* fieldType) { return getField(env, type, name, fieldType); };
        const auto buffer = env.GetObjectField(source, get("plane", "Ljava/nio/ByteBuffer;"));
        checkJava(env);
        const auto bytes = borrowDirectBytes(env, buffer);
        frame.data = bytes.data;
        frame.bytes = bytes.size;
        frame.row_stride = env.GetIntField(source, get("rowStride", "I"));
        frame.pixel_stride = env.GetIntField(source, get("pixelStride", "I"));
        frame.white = env.GetIntField(source, get("whiteLevel", "I"));
        frame.exposure_ns = env.GetLongField(source, get("exposureTimeNs", "J"));
        frame.iso = env.GetIntField(source, get("iso", "I"));
        const auto black = static_cast<jfloatArray>(env.GetObjectField(source, get("blackLevels", "[F")));
        checkJava(env);
        if (!black || env.GetArrayLength(black) != 4) throw std::invalid_argument("Expected four RAW black levels.");
        env.GetFloatArrayRegion(black, 0, 4, frame.black);
        checkJava(env);
        const auto profile = static_cast<jdoubleArray>(env.GetObjectField(source, get("noiseProfile", "[D")));
        checkJava(env);
        if (profile) {
            if (env.GetArrayLength(profile) != jsize(noise.size())) throw std::invalid_argument("Expected four shot/read noise pairs.");
            env.GetDoubleArrayRegion(profile, 0, noise.size(), noise.data());
            checkJava(env);
            frame.noise_profile = noise.data();
        }
        const auto ratios = static_cast<jfloatArray>(env.GetObjectField(source, get("highlightRatios", "[F")));
        checkJava(env);
        if (ratios) {
            if (env.GetArrayLength(ratios) != jsize(gains.size())) throw std::invalid_argument("Expected three highlight color ratios.");
            env.GetFloatArrayRegion(ratios, 0, gains.size(), gains.data());
            checkJava(env);
            frame.highlight_rgb = gains.data();
        }
    }
};

void release(bm_result* result) { bm_destroy(&result); }
} // namespace

extern "C" JNIEXPORT jlong JNICALL Java_app_flash_burstmerge_RawHdr_nativeMerge(
    JNIEnv* jni, jclass, jobject first, jobject second, jint width, jint height, jint sensorX,
    jint sensorY, jint cfa, jint threads, jboolean recover, jdoubleArray diagnostics) {
    auto& env = *jni;
    try {
        if (!first || !second || cfa < 0 || cfa >= 4 || !diagnostics || env.GetArrayLength(diagnostics) != kReportValues) {
            throw std::invalid_argument("Missing RAW frames, valid CFA, or diagnostics storage.");
        }
        const auto type = env.GetObjectClass(first);
        checkJava(env);
        std::array<FrameStorage, 2> storage;
        storage[0].read(env, first, type);
        storage[1].read(env, second, type);
        const bm_frame_v1 frames[2]{storage[0].frame, storage[1].frame};
        bm_geometry_v1 geometry{width, height, sensorX, sensorY, {}};
        std::copy_n(kSensorPatterns[cfa], 4, geometry.sensor_cfa);
        const bm_options_v1 options{threads, recover == JNI_TRUE};
        bm_result* result = nullptr;
        const auto error = bm_merge_v1(frames, 2, &geometry, &options, &result);
        std::unique_ptr<bm_result, decltype(&release)> owned(result, &release);
        switch (error) {
            case BM_OK: break;
            case BM_INVALID_ARGUMENT: throw std::invalid_argument("Invalid RAW buffer, geometry, fixed-ISO bracket, or merge options.");
            case BM_OUT_OF_MEMORY: throw std::bad_alloc();
            default: throw std::runtime_error("BurstMerge native core could not process the bracket.");
        }
        bm_output_v1 view{};
        if (bm_output_view_v1(owned.get(), &view) != BM_OK) throw std::runtime_error("Missing owned Bayer result.");
        std::array<jdouble, kReportValues> report{
            double(view.reference_index), double(view.status), double(view.contributing_cells), double(view.clipped_cells),
            double(view.outside_cells), double(view.shift_x), double(view.shift_y), double(view.textured_tiles),
            double(view.reliable_tiles), view.global_overlap, view.global_correlation, view.local_overlap,
            view.coherent_neighbors, view.min_sample, view.max_sample, double(view.tiles_x), double(view.tiles_y),
            double(view.saturated[0]), double(view.saturated[1]),
        };
        std::copy_n(view.stage_ms, BM_STAGE_COUNT, report.begin() + 19);
        env.SetDoubleArrayRegion(diagnostics, 0, report.size(), report.data());
        checkJava(env);
        return reinterpret_cast<jlong>(owned.release());
    } catch (const PendingJavaException&) {
        return 0;
    } catch (const std::bad_alloc&) {
        reportError(env, "java/lang/OutOfMemoryError", "Insufficient memory for two-frame RAW HDR.");
    } catch (const std::invalid_argument& error) {
        reportError(env, "java/lang/IllegalArgumentException", error.what());
    } catch (const std::exception& error) {
        reportError(env, "java/lang/IllegalStateException", error.what());
    }
    return 0;
}

extern "C" JNIEXPORT jobject JNICALL Java_app_flash_burstmerge_RawHdr_nativeView(JNIEnv* env, jclass, jlong handle) {
    bm_output_v1 view{};
    if (bm_output_view_v1(reinterpret_cast<const bm_result*>(handle), &view) != BM_OK) {
        reportError(*env, "java/lang/IllegalStateException", "The Bayer output is closed.");
        return nullptr;
    }
    return env->NewDirectByteBuffer(const_cast<float*>(view.samples), jlong(view.sample_count * sizeof(float)));
}

extern "C" JNIEXPORT void JNICALL Java_app_flash_burstmerge_RawHdr_nativeClose(JNIEnv*, jclass, jlong handle) {
    release(reinterpret_cast<bm_result*>(handle));
}
