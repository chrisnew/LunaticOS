/* Does CLOCK_MONOTONIC ever go back when it is read on different CPUs in turn?
 *
 *   cc -O2 -pthread -o /tmp/w4w-clockwarp tools/eeepc/clockwarp.c && /tmp/w4w-clockwarp [SECONDS]
 *
 * One thread per CPU, each pinned to its CPU. Under a spin lock each reads the clock, compares it with the value the
 * last reader stored (from whichever CPU) and stores its own: a smaller value is a step back. Prints the reads, the
 * reads that followed one from another CPU, the steps back and the largest, and the clock source. The kernel's own
 * boot test (check_tsc_warp) works the same way; it is skipped with tsc=reliable, so this checks what it would find.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static atomic_flag lock = ATOMIC_FLAG_INIT;
static long long last_ns = -1;
static int last_cpu = -1;
static long long reads, switches, backs, worst;
static atomic_int stop;

static long long now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void *run(void *arg)
{
    int cpu = (int)(long)arg;
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (pthread_setaffinity_np(pthread_self(), sizeof(set), &set)) {
        fprintf(stderr, "cannot pin to CPU %d\n", cpu);
        return NULL;
    }
    while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
        while (atomic_flag_test_and_set_explicit(&lock, memory_order_acquire))
            ;
        long long t = now_ns();
        reads++;
        if (last_cpu >= 0 && last_cpu != cpu) {
            switches++;
            if (t < last_ns) {
                backs++;
                if (last_ns - t > worst)
                    worst = last_ns - t;
            }
        }
        last_ns = t;
        last_cpu = cpu;
        atomic_flag_clear_explicit(&lock, memory_order_release);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 10;
    int cpus = (int)sysconf(_SC_NPROCESSORS_ONLN);
    pthread_t *threads = calloc(cpus, sizeof(*threads));
    for (int i = 0; i < cpus; i++)
        pthread_create(&threads[i], NULL, run, (void *)(long)i);
    sleep(seconds);
    atomic_store(&stop, 1);
    for (int i = 0; i < cpus; i++)
        pthread_join(threads[i], NULL);
    char source[64] = "?";
    FILE *f = fopen("/sys/devices/system/clocksource/clocksource0/current_clocksource", "r");
    if (f) {
        if (fscanf(f, "%63s", source) != 1)
            source[0] = '?', source[1] = 0;
        fclose(f);
    }
    printf("clocksource %s, %d CPUs, %d s: %lld reads, %lld after another CPU, %lld steps back, largest %lld ns\n",
           source, cpus, seconds, reads, switches, backs, worst);
    return backs ? 1 : 0;
}
