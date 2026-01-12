#include "Memory.h"

#if defined(__APPLE__)
#include <mach/mach.h>
std::uint64_t Memory::currentRSSBytes() {
    mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS) return 0;
    return static_cast<std::uint64_t>(info.resident_size);
}
#elif defined(__linux__)
#include <cstdio>
#include <unistd.h>
std::uint64_t Memory::currentRSSBytes() {
    long rss = 0L;
    FILE* fp = std::fopen("/proc/self/statm", "r");
    if (!fp) return 0;
    long pages = 0;
    if (std::fscanf(fp, "%*s%ld", &pages) != 1) { std::fclose(fp); return 0; }
    std::fclose(fp);
    rss = pages * sysconf(_SC_PAGESIZE);
    return static_cast<std::uint64_t>(rss);
}
#else
std::uint64_t Memory::currentRSSBytes() { return 0; }
#endif
