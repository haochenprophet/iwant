#include "fputwc.h"
#include <stdarg.h>
#include <wchar.h>

int Cfputwc::my_init(void *p)
{
	this->name = "Cfputwc";
	this->alias = "fputwc";
	return 0;
}

Cfputwc::Cfputwc()
{
	this->my_init();
}

Cfputwc::~Cfputwc()
{

}

wint_t Cfputwc::fputwc_c(wchar_t wc, FILE* stream)
{
	return fputwc(wc, stream);
}

#ifndef FPUTWC_TEST
#define FPUTWC_TEST 0//1
#endif

#if FPUTWC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FPUTWC_TEST\n\n";

	return 0;
}
#endif
