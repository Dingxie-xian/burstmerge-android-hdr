#pragma once

#include <jni.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace flash::jni {

struct PendingJavaException {};

inline void checkJava(JNIEnv& env) {
    if (env.ExceptionCheck()) throw PendingJavaException{};
}

struct BorrowedBytes {
    const uint8_t* data;
    size_t size;
};

inline BorrowedBytes borrowDirectBytes(JNIEnv& env, jobject buffer) {
    if (!buffer) throw std::invalid_argument("Missing RAW plane buffer.");
    const auto* bytes = static_cast<const uint8_t*>(env.GetDirectBufferAddress(buffer));
    const auto capacity = env.GetDirectBufferCapacity(buffer);
    if (!bytes || capacity < 0) throw std::invalid_argument("Expected a direct RAW plane buffer.");
    const auto cls = env.GetObjectClass(buffer);
    checkJava(env);
    const auto position = env.GetMethodID(cls, "position", "()I");
    checkJava(env);
    const auto limit = env.GetMethodID(cls, "limit", "()I");
    checkJava(env);
    const auto start = env.CallIntMethod(buffer, position);
    checkJava(env);
    const auto end = env.CallIntMethod(buffer, limit);
    checkJava(env);
    env.DeleteLocalRef(cls);
    if (start < 0 || end < start || end > capacity) {
        throw std::invalid_argument("Invalid RAW buffer window.");
    }
    return {bytes + start, size_t(end - start)};
}

inline jfieldID getField(JNIEnv& env, jclass cls, const char* name, const char* type) {
    const auto field = env.GetFieldID(cls, name, type);
    checkJava(env);
    return field;
}

inline void reportError(JNIEnv& env, const char* type, const char* message) {
    if (env.ExceptionCheck()) return;
    if (const auto cls = env.FindClass(type)) env.ThrowNew(cls, message);
}

} // namespace flash::jni
