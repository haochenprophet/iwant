#include "code_verify.h"
#include "code_proc.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#if WINDOWS_OS
#include <windows.h>
#else
#include <unistd.h>
#endif

CcodeVerify::CcodeVerify()
{
	this->my_init();
}

CcodeVerify::~CcodeVerify()
{
}

int CcodeVerify::my_init(void *p)
{
	this->name = "CcodeVerify";
	this->alias = "code_verify";
	this->last_exit = 0;
	return 0;
}

int CcodeVerify::temp_path(std::string &base, const char *suffix)
{
	static int counter = 0;
	const char *dir = nullptr;
	unsigned long pid;
	char path[1024];

	dir = getenv("TEMP");
	if (!dir) dir = getenv("TMP");
	if (!dir) dir = getenv("TMPDIR");
	if (!dir) dir = ".";
#if WINDOWS_OS
	pid = (unsigned long)GetCurrentProcessId();
#else
	pid = (unsigned long)getpid();
#endif
	++counter;
	snprintf(path, sizeof(path), "%s/code_verify_%lu_%d%s", dir, pid, counter, suffix ? suffix : "");
	base = path;
	return 0;
}

int CcodeVerify::read_log(char *path, std::string &text, size_t max_size)
{
	std::ifstream in(path, std::ios::binary);
	char buf[4096];
	size_t total = 0;

	text.clear();
	if (!in.is_open()) return -1;
	while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
	{
		size_t n = (size_t)in.gcount();
		if (total >= max_size) break;
		if (total + n > max_size) n = max_size - total;
		text.append(buf, n);
		total += n;
	}
	in.close();
	return 0;
}

int CcodeVerify::verify_file(char *source, char *target)
{
	std::string artifact;
	std::string obj;
	std::string log_path;
	std::string log;
	char cmd[4096];
	const char *cc;
	const char *pyc;
	const char *ext;
	int code = -1;
	int timed = 0;
	int ret;
	bool py;
	long long elapsed_ms;

	if (nullptr == source || nullptr == target) return 1;
	py = (0 == strcmp(target, "py") || 0 == strcmp(target, "python"));
	if (!py && 0 != strcmp(target, "cpp") && 0 != strcmp(target, "c++"))
	{
		printf("Error:unsupported target:%s (cpp|py)\n", target);
		return 1;
	}
	ext = py ? ".py" : ".cpp";
	this->temp_path(artifact, ext);
	this->temp_path(obj, ".o");
	this->temp_path(log_path, ".log");

	this->gen.s_term = this->s_term;
	if (0 != this->gen.gen_file(source, target, (char *)artifact.c_str()))
	{
		printf("verify_result=fail reason=generate artifact=%s\n", artifact.c_str());
		return 1;
	}
	this->sem.s_term = this->s_term;
	this->sem.check_file(source);
	if (this->sem.errors > 0)
	{
		printf("verify_result=fail reason=semantic sem_errors=%d artifact=%s\n",
			this->sem.errors, artifact.c_str());
		return 1;
	}

	cc = getenv("CODE_CC");
	if (!cc || '\0' == cc[0]) cc = "zig c++";
	pyc = getenv("CODE_PY");
	if (!pyc || '\0' == pyc[0]) pyc = "python";
	if (py) snprintf(cmd, sizeof(cmd), "%s -m py_compile %s", pyc, artifact.c_str());
	else snprintf(cmd, sizeof(cmd), "%s -std=c++11 -c -o %s %s", cc, obj.c_str(), artifact.c_str());

	auto start = std::chrono::steady_clock::now();
	ret = CcodeProc::run(cmd, (char *)log_path.c_str(), 30000, &code, &timed);
	auto end = std::chrono::steady_clock::now();
	elapsed_ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
	this->last_exit = code;

	if (ret != 0)
	{
		printf("verify_result=fail reason=exec artifact=%s\n", artifact.c_str());
		return 2;
	}
	this->read_log((char *)log_path.c_str(), log, 1024 * 1024);
	if (timed || code != 0)
	{
		printf("verify_result=fail exit=%d timed_out=%d duration_ms=%lld artifact=%s\n",
			code, timed, elapsed_ms, artifact.c_str());
		if (!log.empty())
		{
			printf("verify_log:\n%s\n", log.substr(0, 1200).c_str());
		}
		return 1;
	}
	printf("verify_result=pass exit=0 duration_ms=%lld artifact=%s\n", elapsed_ms, artifact.c_str());
	std::remove(obj.c_str());
	std::remove(log_path.c_str());
	return 0;
}

#ifndef CODE_VERIFY_TEST
#define CODE_VERIFY_TEST 0//1
#endif

#if CODE_VERIFY_TEST
int main(int argc, char *argv[])
{
	CcodeVerify v;

	if (argc < 4) return -1;
	v.s_term = argv[2];
	return v.verify_file(argv[1], argv[3]);
}
#endif
