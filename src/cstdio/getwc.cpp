#include "getwc.h"
#include <stdarg.h>
#include <wchar.h>

int Cgetwc::my_init(void *p)
{
	this->name = "Cgetwc";
	this->alias = "getwc";
	return 0;
}

Cgetwc::Cgetwc()
{
	this->my_init();
}

Cgetwc::~Cgetwc()
{

}

wint_t Cgetwc::getwc_c(FILE* stream)
{
	return getwc(stream);
}

#ifndef GETWC_TEST
#define GETWC_TEST 0//1
#endif

#if GETWC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETWC_TEST\n\n";

	return 0;
}
#endif
