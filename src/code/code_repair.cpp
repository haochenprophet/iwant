#include "code_repair.h"
#include "code_proc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#if WINDOWS_OS
#include <windows.h>
#else
#include <unistd.h>
#endif

CcodeRepair::CcodeRepair()
{
	this->my_init();
}

CcodeRepair::~CcodeRepair()
{
}

int CcodeRepair::my_init(void *p)
{
	this->name = "CcodeRepair";
	this->alias = "code_repair";
	this->attempts = 0;
	this->style_used = -1;
	return 0;
}

int CcodeRepair::temp_path(std::string &base, const char *suffix)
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
	snprintf(path, sizeof(path), "%s/code_repair_%lu_%d%s", dir, pid, counter, suffix ? suffix : "");
	base = path;
	return 0;
}

int CcodeRepair::compile_artifact(const std::string &path, char *target)
{
	std::string obj;
	std::string log_path;
	std::string log;
	char cmd[4096];
	const char *cc;
	const char *pyc;
	int code = -1;
	int timed = 0;
	int ret;
	bool py;

	py = (0 == strcmp(target, "py") || 0 == strcmp(target, "python"));
	this->temp_path(obj, py ? ".log" : ".o");
	this->temp_path(log_path, ".log");
	cc = getenv("CODE_CC");
	if (!cc || '\0' == cc[0]) cc = "zig c++";
	pyc = getenv("CODE_PY");
	if (!pyc || '\0' == pyc[0]) pyc = "python";
	if (py) snprintf(cmd, sizeof(cmd), "%s -m py_compile %s", pyc, path.c_str());
	else snprintf(cmd, sizeof(cmd), "%s -std=c++11 -c -o %s %s", cc, obj.c_str(), path.c_str());
	ret = CcodeProc::run(cmd, (char *)log_path.c_str(), 30000, &code, &timed);
	if (0 != ret) return -1;
	{
		std::ifstream in(log_path.c_str(), std::ios::binary);
		char buf[2048];
		if (in.is_open())
		{
			in.read(buf, sizeof(buf) - 1);
			buf[in.gcount()] = '\0';
			log = buf;
			in.close();
		}
	}
	if (0 == code && !timed)
	{
		std::remove(obj.c_str());
		std::remove(log_path.c_str());
		return 0;
	}
	printf("repair_compile_fail exit=%d timed=%d\n", code, timed);
	if (!log.empty()) printf("repair_log:\n%s\n", log.substr(0, 800).c_str());
	std::remove(obj.c_str());
	std::remove(log_path.c_str());
	return 1;
}

int CcodeRepair::repair_file(char *source, char *target, char *out_path)
{
	std::string path;
	int style;
	bool py;

	if (nullptr == source || nullptr == target) return 1;
	py = (0 == strcmp(target, "py") || 0 == strcmp(target, "python"));
	if (!py && 0 != strcmp(target, "cpp") && 0 != strcmp(target, "c++"))
	{
		printf("Error:unsupported target:%s (cpp|py)\n", target);
		return 1;
	}
	this->sem.s_term = this->s_term;
	this->sem.check_file(source);
	if (this->sem.errors > 0)
	{
		printf("repair_result=fail reason=semantic attempts=1\n");
		return 1;
	}
	if (nullptr != out_path && '\0' != out_path[0]) path = out_path;
	else this->temp_path(path, py ? ".py" : ".cpp");
	this->artifact = path;

	for (style = 0; style < 2; ++style)
	{
		++this->attempts;
		if (0 == style && nullptr != getenv("CODE_REPAIR_FORCE_FAIL_FIRST") &&
			'1' == getenv("CODE_REPAIR_FORCE_FAIL_FIRST")[0])
		{
			printf("repair_attempt=%d style=A result=forced_fail\n", this->attempts);
			continue;
		}
		this->gen.style = style;
		this->gen.s_term = this->s_term;
		if (0 != this->gen.gen_file(source, target, (char *)path.c_str()))
		{
			printf("repair_attempt=%d style=%c result=gen_fail\n", this->attempts, style ? 'B' : 'A');
			continue;
		}
		if (0 == this->compile_artifact(path, target))
		{
			this->style_used = style;
			printf("repair_result=pass attempts=%d style=%c artifact=%s\n",
				this->attempts, style ? 'B' : 'A', path.c_str());
			return 0;
		}
		printf("repair_attempt=%d style=%c result=compile_fail\n", this->attempts, style ? 'B' : 'A');
	}
	printf("repair_result=fail attempts=%d\n", this->attempts);
	return 1;
}

#ifndef CODE_REPAIR_TEST
#define CODE_REPAIR_TEST 0//1
#endif

#if CODE_REPAIR_TEST
int main(int argc, char *argv[])
{
	CcodeRepair r;

	if (argc < 4) return -1;
	r.s_term = argv[2];
	return r.repair_file(argv[1], argv[3], nullptr);
}
#endif
