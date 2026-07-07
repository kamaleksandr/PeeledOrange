#pragma once

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

namespace common {

// Логгер
void Log(int level, const char* format, ...);

// Аварийный перезапуск
void Restart(const char* msg, ...);

// Таймер
class Timer {
public:
    Timer();
    void Start();
    uint64_t getSec() const;
    uint64_t getMSec() const;
    uint64_t getUSec() const;
private:
    struct timespec start_time;
};

} // namespace common