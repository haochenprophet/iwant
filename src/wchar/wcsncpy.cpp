#include "wcsncpy.h"
int Cwcsncpy::my_init(void *p)
{
	this->name = "Cwcsncpy";
	this->alias = "wcsncpy";
	return 0;
}

Cwcsncpy::Cwcsncpy()
{
	this->my_init();
}

Cwcsncpy::~Cwcsncpy()
{
}

wchar_t* Cwcsncpy::wcsncpy_c(wchar_t* dest, const wchar_t* src, size_t n)
{
	return wcsncpy(dest, src, n);
}

#ifndef WCSNCPY_TEST
#define WCSNCPY_TEST 0//1
#endif

#if WCSNCPY_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSNCPY_TEST\n\n";
	return 0;
}
#endif
