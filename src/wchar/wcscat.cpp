#include "wcscat.h"
int Cwcscat::my_init(void *p)
{
	this->name = "Cwcscat";
	this->alias = "wcscat";
	return 0;
}

Cwcscat::Cwcscat()
{
	this->my_init();
}

Cwcscat::~Cwcscat()
{
}

wchar_t* Cwcscat::wcscat_c(wchar_t* dest, const wchar_t* src)
{
	return wcscat(dest, src);
}

#ifndef WCSCAT_TEST
#define WCSCAT_TEST 0//1
#endif

#if WCSCAT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCAT_TEST\n\n";
	return 0;
}
#endif
