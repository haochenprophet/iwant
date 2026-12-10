#include "wmemchr.h"
int Cwmemchr::my_init(void *p)
{
	this->name = "Cwmemchr";
	this->alias = "wmemchr";
	return 0;
}

Cwmemchr::Cwmemchr()
{
	this->my_init();
}

Cwmemchr::~Cwmemchr()
{
}

wchar_t* Cwmemchr::wmemchr_c(const wchar_t* s, wchar_t c, size_t n)
{
	return const_cast<wchar_t*>(wmemchr(s, c, n));
}

#ifndef WMEMCHR_TEST
#define WMEMCHR_TEST 0//1
#endif

#if WMEMCHR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WMEMCHR_TEST\n\n";
	return 0;
}
#endif
