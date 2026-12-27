#pragma once
#include <stdint.h>
#include <psapi.h>

static double processMs(HANDLE process=GetCurrentProcess()){
    FILETIME c,e,k,u;
    if(!GetProcessTimes(process,&c,&e,&k,&u))return 0;
    auto ticks=[](const FILETIME& t){return (uint64_t(t.dwHighDateTime)<<32)+t.dwLowDateTime;};
    return (ticks(k)+ticks(u))*.0001;
}
static double residentMiB(HANDLE process=GetCurrentProcess()){
    PROCESS_MEMORY_COUNTERS info{};
    GetProcessMemoryInfo(process,&info,sizeof(info));
    return info.WorkingSetSize/1048576.;
}
static double cpuPercent(double milliseconds,double seconds){
    return milliseconds/(10.*seconds*GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
}

// Windows 11 PROCESS_MEMORY_COUNTERS_EX2 adds these two fields to EX.
static double privateResidentMiB(HANDLE process=GetCurrentProcess()){
    struct Counters{ PROCESS_MEMORY_COUNTERS_EX base; SIZE_T privateWS; UINT64 sharedCommit; };
    Counters c{};
    if(!GetProcessMemoryInfo(process,(PROCESS_MEMORY_COUNTERS*)&c,sizeof(c))||
       c.base.cb<offsetof(Counters,privateWS)+sizeof(SIZE_T))return -1;
    return c.privateWS/1048576.;
}
