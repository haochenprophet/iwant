#include "putwc.h"
#include <stdarg.h>
#include <wchar.h>

int Cputwc::my_init(void *p)
{
	this->name = "Cputwc";
	this->alias = "putwc";
	return 0;
}

Cputwc::Cputwc()
{
	this->my_init();
}

Cputwc::~Cputwc()
{

}

wint_t Cputwc::putwc_c(wchar_t wc, FILE* stream)
{
	return putwc(wc, stream);
}

#ifndef PUTWC_TEST
#define PUTWC_TEST 0//1
#endif

#if PUTWC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "PUTWC_TEST\n\n";

	return 0;
}
#endif
