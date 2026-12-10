#include "wcsncat.h"
int Cwcsncat::my_init(void *p)
{
	this->name = "Cwcsncat";
	this->alias = "wcsncat";
	return 0;
}

Cwcsncat::Cwcsncat()
{
	this->my_init();
}

Cwcsncat::~Cwcsncat()
{
}

wchar_t* Cwcsncat::wcsncat_c(wchar_t* dest, const wchar_t* src, size_t n)
{
	return wcsncat(dest, src, n);
}

#ifndef WCSNCAT_TEST
#define WCSNCAT_TEST 0//1
#endif

#if WCSNCAT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSNCAT_TEST\n\n";
	return 0;
}
#endif
