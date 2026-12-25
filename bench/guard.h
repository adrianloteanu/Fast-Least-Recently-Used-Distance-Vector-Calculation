#pragma once
#include <cstdlib>
#include <stdexcept>
#include <sys/resource.h>
#ifdef __APPLE__
#include <pthread/qos.h>
#include <mach/mach.h>
#endif

inline double peakMiB() {
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage failed");
#ifdef __APPLE__
    return usage.ru_maxrss / 1048576.0;
#else
    return usage.ru_maxrss / 1024.0;
#endif
}

// An opt-in stop threshold for known workloads, not an allocation limit.
struct BenchmarkGuard {
    bool enabled = std::getenv("LDV_BENCH_GUARD") != nullptr;
    unsigned blocks = 0;
    BenchmarkGuard() {
#ifdef __APPLE__
        if (enabled && (pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0)
                        || qos_class_self() != QOS_CLASS_USER_INITIATED))
            throw std::runtime_error("could not set user-initiated QoS");
#endif
    }
    void check() const {
        if (!enabled) return;
        if (peakMiB() >= 2048) throw std::runtime_error("peak RSS reached 2 GiB");
#ifdef __APPLE__
        task_vm_info_data_t vm{};
        mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
        if (task_info(mach_task_self(), TASK_VM_INFO,
                      reinterpret_cast<task_info_t>(&vm), &count) != KERN_SUCCESS)
            throw std::runtime_error("memory check failed");
        if (vm.phys_footprint >= (2ULL << 30))
            throw std::runtime_error("physical footprint reached 2 GiB");
#endif
    }
    void operator()() {
        if (enabled && (blocks++ % 64 == 0)) check();
    }
};
