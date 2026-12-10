#include "wcscpy.h"
int Cwcscpy::my_init(void *p)
{
	this->name = "Cwcscpy";
	this->alias = "wcscpy";
	return 0;
}

Cwcscpy::Cwcscpy()
{
	this->my_init();
}

Cwcscpy::~Cwcscpy()
{
}

wchar_t* Cwcscpy::wcscpy_c(wchar_t* dest, const wchar_t* src)
{
	return wcscpy(dest, src);
}

#ifndef WCSCPY_TEST
#define WCSCPY_TEST 0//1
#endif

#if WCSCPY_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCPY_TEST\n\n";
	return 0;
}
#endif
