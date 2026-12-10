#include "wcsncmp.h"
int Cwcsncmp::my_init(void *p)
{
	this->name = "Cwcsncmp";
	this->alias = "wcsncmp";
	return 0;
}

Cwcsncmp::Cwcsncmp()
{
	this->my_init();
}

Cwcsncmp::~Cwcsncmp()
{
}

int Cwcsncmp::wcsncmp_c(const wchar_t* s1, const wchar_t* s2, size_t n)
{
	return wcsncmp(s1, s2, n);
}

#ifndef WCSNCMP_TEST
#define WCSNCMP_TEST 0//1
#endif

#if WCSNCMP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSNCMP_TEST\n\n";
	return 0;
}
#endif
