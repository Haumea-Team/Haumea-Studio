// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <functional>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/types.h>
#endif

// stdout and stderr piped together, stdin open (childprocess.cpp).
struct Process {
#ifdef _WIN32
	HANDLE process = nullptr, out = nullptr, in = nullptr;
#else
	pid_t pid = -1;
	int out = -1, in = -1;
#endif
	std::string output;	// with keepOutput
	std::string partial;	// line being read
	bool keepOutput = false;
	int exitCode = 0;
};

// Windows' quoting rules on Windows.
std::string ProcessQuote(const std::string &arg);
// env adds NAME=value entries to the environment.
bool ProcessSpawn(Process *p, const std::vector<std::string> &argv, const std::string &dir,
	const std::vector<std::string> &env);
bool ProcessRunning(const Process *p);
// Line at a time into onLine. False once exited (exitCode set).
bool ProcessPoll(Process *p, const std::function<void(const std::string&)> &onLine);
void ProcessWriteInput(Process *p, const char *text);
// Also kills its children; onLine gets the remaining output.
void ProcessKill(Process *p, const std::function<void(const std::string&)> &onLine);

#ifndef _WIN32
// Built before fork: the child of a threaded process (the GL driver's) must not allocate.
struct ProcessExecArgs {
	std::vector<std::string> strings;
	std::vector<char*> argv, envp;
};
void ProcessMakeExecArgs(ProcessExecArgs *out, const std::vector<std::string> &argv,
	const std::vector<std::string> &env);
#endif
