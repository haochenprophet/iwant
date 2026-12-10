#include "fputws.h"
#include <stdarg.h>
#include <wchar.h>

int Cfputws::my_init(void *p)
{
	this->name = "Cfputws";
	this->alias = "fputws";
	return 0;
}

Cfputws::Cfputws()
{
	this->my_init();
}

Cfputws::~Cfputws()
{

}

int Cfputws::fputws_c(const wchar_t* str, FILE* stream)
{
	return fputws(str, stream);
}

#ifndef FPUTWS_TEST
#define FPUTWS_TEST 0//1
#endif

#if FPUTWS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FPUTWS_TEST\n\n";

	return 0;
}
#endif
