#include "metrics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    CpuSampler s = {0};
    CpuTimes t = {100, 200, 100};
    assert(cpu_usage(&s, &t) == NO_READING);
    t = (CpuTimes){130, 240, 120};
    assert(cpu_usage(&s, &t) == 500);
    t = (CpuTimes){230, 340, 120};
    assert(cpu_usage(&s, &t) == 0);
    t = (CpuTimes){230, 340, 180};
    assert(cpu_usage(&s, &t) == 1000);
    assert(cpu_usage(&s, &t) == NO_READING);
    t.idle = 0;
    assert(cpu_usage(&s, &t) == NO_READING);
    assert(cpu_usage(&s, NULL) == NO_READING);
    assert(cpu_usage(&s, &t) == NO_READING);
    assert(memory_usage(100, 45) == 550);
    assert(memory_usage(3, 1) == 667);
    assert(memory_usage(0, 0) == NO_READING);
    assert(memory_usage(10, 11) == NO_READING);
    assert(memory_usage(UINT64_MAX, 0) == 1000);

    CoreTempData d = {0};
    assert(hottest_core(&d) == NO_READING);
    d.cpus = 2; d.cores = 2;
    d.temp[0] = NAN; d.temp[1] = 45.5f; d.temp[2] = INFINITY; d.temp[3] = 67.25f;
    assert(hottest_core(&d) == 673);
    d.fahrenheit = 1;
    d.temp[3] = 140;
    assert(hottest_core(&d) == 600);
    d.fahrenheit = 0; d.delta = 1;
    d.tj_max[0] = 100; d.tj_max[1] = 95;
    d.temp[3] = 15;
    assert(hottest_core(&d) == 800);
    d.delta = 0; d.cores = UINT32_MAX;
    assert(hottest_core(&d) == NO_READING);
    d.cores = 2; d.cpus = 128; d.temp[255] = 120;
    assert(hottest_core(&d) == 1200);
    d.cpus++;
    assert(hottest_core(&d) == NO_READING);

    for (unsigned i = 0; i < 1000000; ++i) {
        t.idle += i % 101; t.kernel += 100; t.user += 100;
        int cpu = cpu_usage(&s, &t);
        assert(cpu == 1000 - (int)(i % 101) * 5);
        d.cpus = 1 + i % 150; d.cores = i % 270;
        int temp = hottest_core(&d);
        assert(temp == NO_READING || (temp >= 0 && temp <= 1500));
    }
    puts("metrics: PASS");
    return 0;
}
