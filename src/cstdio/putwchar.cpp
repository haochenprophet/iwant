#include "putwchar.h"
#include <stdarg.h>
#include <wchar.h>

int Cputwchar::my_init(void *p)
{
	this->name = "Cputwchar";
	this->alias = "putwchar";
	return 0;
}

Cputwchar::Cputwchar()
{
	this->my_init();
}

Cputwchar::~Cputwchar()
{

}

wint_t Cputwchar::putwchar_c(wchar_t wc)
{
	return putwchar(wc);
}

#ifndef PUTWCHAR_TEST
#define PUTWCHAR_TEST 0//1
#endif

#if PUTWCHAR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "PUTWCHAR_TEST\n\n";

	return 0;
}
#endif
