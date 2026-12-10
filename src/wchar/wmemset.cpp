#include "wmemset.h"
int Cwmemset::my_init(void *p)
{
	this->name = "Cwmemset";
	this->alias = "wmemset";
	return 0;
}

Cwmemset::Cwmemset()
{
	this->my_init();
}

Cwmemset::~Cwmemset()
{
}

wchar_t* Cwmemset::wmemset_c(wchar_t* s, wchar_t c, size_t n)
{
	return wmemset(s, c, n);
}

#ifndef WMEMSET_TEST
#define WMEMSET_TEST 0//1
#endif

#if WMEMSET_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WMEMSET_TEST\n\n";
	return 0;
}
#endif
