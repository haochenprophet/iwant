#include "getwchar.h"
#include <stdarg.h>
#include <wchar.h>

int Cgetwchar::my_init(void *p)
{
	this->name = "Cgetwchar";
	this->alias = "getwchar";
	return 0;
}

Cgetwchar::Cgetwchar()
{
	this->my_init();
}

Cgetwchar::~Cgetwchar()
{

}

wint_t Cgetwchar::getwchar_c(void)
{
	return getwchar();
}

#ifndef GETWCHAR_TEST
#define GETWCHAR_TEST 0//1
#endif

#if GETWCHAR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETWCHAR_TEST\n\n";

	return 0;
}
#endif
