#include "wcschr.h"
int Cwcschr::my_init(void *p)
{
	this->name = "Cwcschr";
	this->alias = "wcschr";
	return 0;
}

Cwcschr::Cwcschr()
{
	this->my_init();
}

Cwcschr::~Cwcschr()
{
}

wchar_t* Cwcschr::wcschr_c(const wchar_t* s, wchar_t c)
{
	return const_cast<wchar_t*>(wcschr(s, c));
}

#ifndef WCSCHR_TEST
#define WCSCHR_TEST 0//1
#endif

#if WCSCHR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCHR_TEST\n\n";
	return 0;
}
#endif
