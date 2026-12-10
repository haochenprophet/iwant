#include "wcspbrk.h"
int Cwcspbrk::my_init(void *p)
{
	this->name = "Cwcspbrk";
	this->alias = "wcspbrk";
	return 0;
}

Cwcspbrk::Cwcspbrk()
{
	this->my_init();
}

Cwcspbrk::~Cwcspbrk()
{
}

wchar_t* Cwcspbrk::wcspbrk_c(const wchar_t* s, const wchar_t* accept)
{
	return const_cast<wchar_t*>(wcspbrk(s, accept));
}

#ifndef WCSPBRK_TEST
#define WCSPBRK_TEST 0//1
#endif

#if WCSPBRK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSPBRK_TEST\n\n";
	return 0;
}
#endif
