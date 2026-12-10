#include "wmemcpy.h"
int Cwmemcpy::my_init(void *p)
{
	this->name = "Cwmemcpy";
	this->alias = "wmemcpy";
	return 0;
}

Cwmemcpy::Cwmemcpy()
{
	this->my_init();
}

Cwmemcpy::~Cwmemcpy()
{
}

wchar_t* Cwmemcpy::wmemcpy_c(wchar_t* dest, const wchar_t* src, size_t n)
{
	return wmemcpy(dest, src, n);
}

#ifndef WMEMCPY_TEST
#define WMEMCPY_TEST 0//1
#endif

#if WMEMCPY_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WMEMCPY_TEST\n\n";
	return 0;
}
#endif
