#include "fgetwc.h"
#include <stdarg.h>
#include <wchar.h>

int Cfgetwc::my_init(void *p)
{
	this->name = "Cfgetwc";
	this->alias = "fgetwc";
	return 0;
}

Cfgetwc::Cfgetwc()
{
	this->my_init();
}

Cfgetwc::~Cfgetwc()
{

}

wint_t Cfgetwc::fgetwc_c(FILE* stream)
{
	return fgetwc(stream);
}

#ifndef FGETWC_TEST
#define FGETWC_TEST 0//1
#endif

#if FGETWC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FGETWC_TEST\n\n";

	return 0;
}
#endif
