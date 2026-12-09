#pragma once
#include <cstdio>

#ifdef __ANDROID__
#include <android/log.h>
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "OodieBoodie", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "OodieBoodie", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OodieBoodie", __VA_ARGS__)
#else
#define OB_LOG(tag, ...)               \
    do {                               \
        std::fprintf(stderr, tag " "); \
        std::fprintf(stderr, __VA_ARGS__); \
        std::fprintf(stderr, "\n");    \
    } while (0)
#define LOGI(...) OB_LOG("[I]", __VA_ARGS__)
#define LOGW(...) OB_LOG("[W]", __VA_ARGS__)
#define LOGE(...) OB_LOG("[E]", __VA_ARGS__)
#endif
