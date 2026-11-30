#include "code_proc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if WINDOWS_OS
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#endif

CcodeProc::CcodeProc()
{
	this->my_init();
}

CcodeProc::~CcodeProc()
{
}

int CcodeProc::my_init(void *p)
{
	this->name = "CcodeProc";
	this->alias = "code_proc";
	return 0;
}

int CcodeProc::run(char *cmd, char *out_file, int timeout_ms, int *exit_code, int *timed_out)
{
	if (nullptr == cmd || nullptr == out_file) return 2;
	if (exit_code) *exit_code = -1;
	if (timed_out) *timed_out = 0;
#if WINDOWS_OS
	{
		HANDLE h_out;
		HANDLE h_input;
		STARTUPINFOA si;
		PROCESS_INFORMATION pi;
		char line[4096];
		DWORD code = (DWORD)-1;
		DWORD wait_ret;

		h_out = CreateFileA(out_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (INVALID_HANDLE_VALUE == h_out) return 2;
		h_input = GetStdHandle(STD_INPUT_HANDLE);
		memset(&si, 0, sizeof(si));
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESTDHANDLES;
		si.hStdInput = h_input;
		si.hStdOutput = h_out;
		si.hStdError = h_out;
		memset(&pi, 0, sizeof(pi));
		snprintf(line, sizeof(line), "%s", cmd);
		if (!CreateProcessA(nullptr, line, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
		{
			CloseHandle(h_out);
			return 2;
		}
		wait_ret = WaitForSingleObject(pi.hProcess, (DWORD)timeout_ms);
		if (WAIT_TIMEOUT == wait_ret)
		{
			TerminateProcess(pi.hProcess, 124);
			if (timed_out) *timed_out = 1;
			WaitForSingleObject(pi.hProcess, 5000);
		}
		GetExitCodeProcess(pi.hProcess, &code);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
		CloseHandle(h_out);
		if (exit_code) *exit_code = (int)code;
		return 0;
	}
#else
	{
		int fd;
		int status = 0;
		int waited = 0;
		pid_t pid;
		char buf[4096];
		char *argv[128];
		int argc = 0;
		char *token;
		char *save = nullptr;

		fd = open(out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) return 2;
		snprintf(buf, sizeof(buf), "%s", cmd);
		token = strtok_r(buf, " \t", &save);
		while (token && argc < 127)
		{
			argv[argc++] = token;
			token = strtok_r(nullptr, " \t", &save);
		}
		argv[argc] = nullptr;
		if (0 == argc) { close(fd); return 2; }
		pid = fork();
		if (pid < 0) { close(fd); return 2; }
		if (0 == pid)
		{
			dup2(fd, STDOUT_FILENO);
			dup2(fd, STDERR_FILENO);
			close(fd);
			execvp(argv[0], argv);
			_exit(127);
		}
		close(fd);
		while (waited < timeout_ms)
		{
			pid_t r = waitpid(pid, &status, WNOHANG);
			if (r == pid) break;
			usleep(10000);
			waited += 10;
		}
		if (waited >= timeout_ms)
		{
			kill(pid, SIGKILL);
			waitpid(pid, &status, 0);
			if (timed_out) *timed_out = 1;
		}
		if (exit_code) *exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : (128 + WTERMSIG(status));
		return 0;
	}
#endif
}

#ifndef CODE_PROC_TEST
#define CODE_PROC_TEST 0//1
#endif

#if CODE_PROC_TEST
int main(int argc, char *argv[])
{
	int code = -1;
	int timeout = 0;
	int ret;

	if (argc < 3) return -1;
	ret = CcodeProc::run(argv[1], argv[2], 5000, &code, &timeout);
	printf("proc_ret=%d exit=%d timeout=%d\n", ret, code, timeout);
	return ret;
}
#endif
