#include "ungetwc.h"
#include <stdarg.h>
#include <wchar.h>

int Cungetwc::my_init(void *p)
{
	this->name = "Cungetwc";
	this->alias = "ungetwc";
	return 0;
}

Cungetwc::Cungetwc()
{
	this->my_init();
}

Cungetwc::~Cungetwc()
{

}

wint_t Cungetwc::ungetwc_c(wint_t wc, FILE* stream)
{
	return ungetwc(wc, stream);
}

#ifndef UNGETWC_TEST
#define UNGETWC_TEST 0//1
#endif

#if UNGETWC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "UNGETWC_TEST\n\n";

	return 0;
}
#endif
