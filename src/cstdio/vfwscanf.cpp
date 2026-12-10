#include "vfwscanf.h"
#include <stdarg.h>
#include <wchar.h>

int Cvfwscanf::my_init(void *p)
{
	this->name = "Cvfwscanf";
	this->alias = "vfwscanf";
	return 0;
}

Cvfwscanf::Cvfwscanf()
{
	this->my_init();
}

Cvfwscanf::~Cvfwscanf()
{

}

int Cvfwscanf::vfwscanf_c(FILE* stream, const wchar_t* format, va_list arg)
{
	return vfwscanf(stream, format, arg);
}

#ifndef VFWSCANF_TEST
#define VFWSCANF_TEST 0//1
#endif

#if VFWSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VFWSCANF_TEST\n\n";

	return 0;
}
#endif
