#include "wcslen.h"
int Cwcslen::my_init(void *p)
{
	this->name = "Cwcslen";
	this->alias = "wcslen";
	return 0;
}

Cwcslen::Cwcslen()
{
	this->my_init();
}

Cwcslen::~Cwcslen()
{
}

size_t Cwcslen::wcslen_c(const wchar_t* s)
{
	return wcslen(s);
}

#ifndef WCSLEN_TEST
#define WCSLEN_TEST 0//1
#endif

#if WCSLEN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSLEN_TEST\n\n";
	return 0;
}
#endif
