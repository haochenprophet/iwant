#include "wcscmp.h"
int Cwcscmp::my_init(void *p)
{
	this->name = "Cwcscmp";
	this->alias = "wcscmp";
	return 0;
}

Cwcscmp::Cwcscmp()
{
	this->my_init();
}

Cwcscmp::~Cwcscmp()
{
}

int Cwcscmp::wcscmp_c(const wchar_t* s1, const wchar_t* s2)
{
	return wcscmp(s1, s2);
}

#ifndef WCSCMP_TEST
#define WCSCMP_TEST 0//1
#endif

#if WCSCMP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCMP_TEST\n\n";
	return 0;
}
#endif
