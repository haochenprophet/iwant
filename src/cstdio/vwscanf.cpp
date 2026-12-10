#include "vwscanf.h"
#include <stdarg.h>
#include <wchar.h>

int Cvwscanf::my_init(void *p)
{
	this->name = "Cvwscanf";
	this->alias = "vwscanf";
	return 0;
}

Cvwscanf::Cvwscanf()
{
	this->my_init();
}

Cvwscanf::~Cvwscanf()
{

}

int Cvwscanf::vwscanf_c(const wchar_t* format, va_list arg)
{
	return vwscanf(format, arg);
}

#ifndef VWSCANF_TEST
#define VWSCANF_TEST 0//1
#endif

#if VWSCANF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "VWSCANF_TEST\n\n";

	return 0;
}
#endif
