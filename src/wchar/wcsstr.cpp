#include "wcsstr.h"
int Cwcsstr::my_init(void *p)
{
	this->name = "Cwcsstr";
	this->alias = "wcsstr";
	return 0;
}

Cwcsstr::Cwcsstr()
{
	this->my_init();
}

Cwcsstr::~Cwcsstr()
{
}

wchar_t* Cwcsstr::wcsstr_c(const wchar_t* haystack, const wchar_t* needle)
{
	return const_cast<wchar_t*>(wcsstr(haystack, needle));
}

#ifndef WCSSTR_TEST
#define WCSSTR_TEST 0//1
#endif

#if WCSSTR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSSTR_TEST\n\n";
	return 0;
}
#endif
