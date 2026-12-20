#include "swscanf.h"
#include "fwide.h"
#include <stdarg.h>
#include <wchar.h>

int Cswscanf::my_init(void *p)
{
	this->name = "Cswscanf";
	this->alias = "swscanf";
	return 0;
}

Cswscanf::Cswscanf()
{
	this->my_init();
}

Cswscanf::~Cswscanf()
{

}

int Cswscanf::swscanf_c(const wchar_t* s, const wchar_t* format, ...)
{
	va_list arg;
	int done;

	va_start(arg, format);
#if WINDOWS_OS
	// MSVCRT import library lacks vswscanf; emulate via a wide temp stream.
	{
		FILE* stream = tmpfile();

		if (stream == nullptr) { va_end(arg); return -1; }
		Cfwide::fwide_c(stream, 1);
		if (fputws(s, stream) < 0) { fclose(stream); va_end(arg); return -1; }
		fflush(stream);
		rewind(stream);
		done = vfwscanf(stream, format, arg);
		fclose(stream);
	}
#else
	done = vswscanf(s, format, arg);
#endif
	va_end(arg);
	return done;
}

#ifndef SWSCANF_TEST
#define SWSCANF_TEST 0//1
#endif

#if SWSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "SWSCANF_TEST\n\n";

	return 0;
}
#endif
