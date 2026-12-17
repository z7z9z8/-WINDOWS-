#ifndef MINITASK_METRICS_H
#define MINITASK_METRICS_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

enum { NO_READING = -1, NO_SENSOR = -2 };

typedef struct {
    uint64_t idle, kernel, user;
} CpuTimes;

typedef struct {
    CpuTimes last;
    bool ready;
} CpuSampler;

/* Percentages are stored as tenths of a percent. */
static int usage(uint64_t used, uint64_t total)
{
    if (!total || used > total) return NO_READING;
    return (int)((double)used * 1000.0 / (double)total + 0.5);
}

static int cpu_usage(CpuSampler *s, const CpuTimes *now)
{
    if (!now) {
        s->ready = false;
        return NO_READING;
    }
    CpuTimes old = s->last;
    bool valid = s->ready;
    s->last = *now;
    s->ready = true;
    if (!valid || now->idle < old.idle || now->kernel < old.kernel ||
        now->user < old.user) return NO_READING;
    uint64_t kernel = now->kernel - old.kernel;
    uint64_t user = now->user - old.user;
    uint64_t idle = now->idle - old.idle;
    if (UINT64_MAX - kernel < user) return NO_READING;
    uint64_t total = kernel + user; /* GetSystemTimes includes idle in kernel. */
    if (idle > total) return NO_READING;
    return usage(total - idle, total);
}

static int memory_usage(uint64_t total, uint64_t available)
{
    return available > total ? NO_READING : usage(total - available, total);
}

/* Common prefix of CoreTempMappingObjectEx and CoreTempMappingObject.
   https://www.alcpu.com/CoreTemp/developers.html */
typedef struct {
    uint32_t load[256], tj_max[128], cores, cpus;
    float temp[256], vid, cpu_speed, fsb_speed, multiplier;
    char name[100];
    uint8_t fahrenheit, delta;
} CoreTempData;
#define SENSOR_BYTES (offsetof(CoreTempData, delta) + 1u)
_Static_assert(offsetof(CoreTempData, temp) == 1544 && SENSOR_BYTES == 2686,
               "Core Temp shared memory layout mismatch");

/* Read a private snapshot. Shared data must never control an unchecked index. */
static int hottest_core(const CoreTempData *s)
{
    if (!s->cpus || s->cpus > 128 || !s->cores || s->cores > 256 / s->cpus ||
        s->fahrenheit > 1 || s->delta > 1) return NO_READING;
    double peak = -1;
    for (uint32_t i = 0; i < s->cores * s->cpus; ++i) {
        double value = s->temp[i];
        if (s->delta) {
            double limit = s->tj_max[i / s->cores];
            if (!(limit > 0 && limit <= (s->fahrenheit ? 302 : 150))) continue;
            value = limit - value;
        }
        if (s->fahrenheit) value = (value - 32.0) / 1.8;
        /* Reject missing, non-finite and implausible readings. */
        if (value > 0 && value <= 150 && value > peak) peak = value;
    }
    return peak < 0 ? NO_READING : (int)(peak * 10.0 + 0.5);
}
#endif
