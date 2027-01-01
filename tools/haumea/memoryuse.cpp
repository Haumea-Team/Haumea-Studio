// SPDX-License-Identifier: GPL-2.0-or-later
#include "memoryuse.h"

#include <algorithm>
#include <chrono>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/sysctl.h>
#include <unistd.h>
#endif

#if !defined(_WIN32) && !defined(__APPLE__)
// A "Name:   123 kB" line of a /proc file, in bytes.
static uint64_t
procLine(const char *path, const char *name)
{
	FILE *f = fopen(path, "r");
	if(f == nullptr)
		return 0;
	char line[256];
	unsigned long long kb = 0;
	size_t n = strlen(name);
	while(fgets(line, sizeof(line), f))
		if(strncmp(line, name, n) == 0 && line[n] == ':'){
			sscanf(line + n + 1, "%llu", &kb);
			break;
		}
	fclose(f);
	return (uint64_t)kb * 1024;
}
#endif

static MemoryUse
readMemoryUse(void)
{
	MemoryUse m = {};
#ifdef _WIN32
	// Windows 7's own export, so no psapi.lib is needed.
	typedef BOOL (WINAPI *GetInfo)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
	static GetInfo getInfo = (GetInfo)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
	PROCESS_MEMORY_COUNTERS c = {};
	c.cb = sizeof(c);
	if(getInfo && getInfo(GetCurrentProcess(), &c, sizeof(c))){
		m.used = c.WorkingSetSize;
		m.peak = c.PeakWorkingSetSize;
	}
	MEMORYSTATUSEX s = {};
	s.dwLength = sizeof(s);
	if(GlobalMemoryStatusEx(&s)){
		m.total = s.ullTotalPhys;
		m.available = s.ullAvailPhys;
	}
#elif defined(__APPLE__)
	mach_task_basic_info info = {};
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
	if(task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) == KERN_SUCCESS){
		m.used = info.resident_size;
		m.peak = info.resident_size_max;
	}
	uint64_t total = 0;
	size_t size = sizeof(total);
	if(sysctlbyname("hw.memsize", &total, &size, nullptr, 0) == 0)
		m.total = total;
	vm_statistics64_data_t vm = {};
	count = HOST_VM_INFO64_COUNT;
	static mach_port_t host = mach_host_self();
	if(host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vm, &count) == KERN_SUCCESS)
		m.available = ((uint64_t)vm.free_count + vm.inactive_count) * (uint64_t)getpagesize();
#else
	m.used = procLine("/proc/self/status", "VmRSS");
	m.peak = procLine("/proc/self/status", "VmHWM");
	m.total = procLine("/proc/meminfo", "MemTotal");
	m.available = procLine("/proc/meminfo", "MemAvailable");
#endif
	m.peak = std::max(m.peak, m.used);
	return m;
}

const MemoryUse&
GetMemoryUse(void)
{
	typedef std::chrono::steady_clock Clock;
	static MemoryUse use = {};
	static Clock::time_point next;
	Clock::time_point now = Clock::now();
	if(now >= next){
		use = readMemoryUse();
		next = now + std::chrono::seconds(1);
	}
	return use;
}
