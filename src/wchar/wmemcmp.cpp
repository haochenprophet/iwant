#include "wmemcmp.h"
int Cwmemcmp::my_init(void *p)
{
	this->name = "Cwmemcmp";
	this->alias = "wmemcmp";
	return 0;
}

Cwmemcmp::Cwmemcmp()
{
	this->my_init();
}

Cwmemcmp::~Cwmemcmp()
{
}

int Cwmemcmp::wmemcmp_c(const wchar_t* s1, const wchar_t* s2, size_t n)
{
	return wmemcmp(s1, s2, n);
}

#ifndef WMEMCMP_TEST
#define WMEMCMP_TEST 0//1
#endif

#if WMEMCMP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WMEMCMP_TEST\n\n";
	return 0;
}
#endif
