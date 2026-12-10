#include "wmemmove.h"
int Cwmemmove::my_init(void *p)
{
	this->name = "Cwmemmove";
	this->alias = "wmemmove";
	return 0;
}

Cwmemmove::Cwmemmove()
{
	this->my_init();
}

Cwmemmove::~Cwmemmove()
{
}

wchar_t* Cwmemmove::wmemmove_c(wchar_t* dest, const wchar_t* src, size_t n)
{
	return wmemmove(dest, src, n);
}

#ifndef WMEMMOVE_TEST
#define WMEMMOVE_TEST 0//1
#endif

#if WMEMMOVE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WMEMMOVE_TEST\n\n";
	return 0;
}
#endif
