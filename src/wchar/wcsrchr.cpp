#include "wcsrchr.h"
int Cwcsrchr::my_init(void *p)
{
	this->name = "Cwcsrchr";
	this->alias = "wcsrchr";
	return 0;
}

Cwcsrchr::Cwcsrchr()
{
	this->my_init();
}

Cwcsrchr::~Cwcsrchr()
{
}

wchar_t* Cwcsrchr::wcsrchr_c(const wchar_t* s, wchar_t c)
{
	return const_cast<wchar_t*>(wcsrchr(s, c));
}

#ifndef WCSRCHR_TEST
#define WCSRCHR_TEST 0//1
#endif

#if WCSRCHR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSRCHR_TEST\n\n";
	return 0;
}
#endif
