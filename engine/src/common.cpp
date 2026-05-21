#include "common/common.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

namespace common {

void Log(int level, const char* format, ...) {
    (void)level;
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
}

void Restart(const char* msg, ...) {
    va_list args;
    va_start(args, msg);
    vfprintf(stderr, msg, args);
    va_end(args);
    exit(1);
}

Timer::Timer() {
    Start();
}

void Timer::Start() {
    clock_gettime(CLOCK_MONOTONIC, &start_time);
}

uint64_t Timer::getSec() const {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start_time.tv_sec);
}

uint64_t Timer::getMSec() const {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    uint64_t sec_diff = now.tv_sec - start_time.tv_sec;
    uint64_t nsec_diff = now.tv_nsec - start_time.tv_nsec;
    return sec_diff * 1000 + nsec_diff / 1000000;
}

uint64_t Timer::getUSec() const {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    uint64_t sec_diff = now.tv_sec - start_time.tv_sec;
    uint64_t nsec_diff = now.tv_nsec - start_time.tv_nsec;
    return sec_diff * 1000000 + nsec_diff / 1000;
}

} // namespace common