#include "vswscanf.h"
#include "fwide.h"
#include <stdarg.h>
#include <wchar.h>

int Cvswscanf::my_init(void *p)
{
	this->name = "Cvswscanf";
	this->alias = "vswscanf";
	return 0;
}

Cvswscanf::Cvswscanf()
{
	this->my_init();
}

Cvswscanf::~Cvswscanf()
{

}

int Cvswscanf::vswscanf_c(const wchar_t* s, const wchar_t* format, va_list arg)
{
#if WINDOWS_OS
	// The MSVCRT import library used by the validation build does not export
	// vswscanf; emulate it with a wide-oriented temporary stream + vfwscanf.
	FILE* stream;
	int done;

	if (s == nullptr || format == nullptr) return -1;
	stream = tmpfile();
	if (stream == nullptr) return -1;
	Cfwide::fwide_c(stream, 1);
	if (fputws(s, stream) < 0) { fclose(stream); return -1; }
	fflush(stream);
	rewind(stream);
	done = vfwscanf(stream, format, arg);
	fclose(stream);
	return done;
#else
	return vswscanf(s, format, arg);
#endif
}

#ifndef VSWSCANF_TEST
#define VSWSCANF_TEST 0//1
#endif

#if VSWSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VSWSCANF_TEST\n\n";

	return 0;
}
#endif
