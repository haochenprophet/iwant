#include "wcscspn.h"
int Cwcscspn::my_init(void *p)
{
	this->name = "Cwcscspn";
	this->alias = "wcscspn";
	return 0;
}

Cwcscspn::Cwcscspn()
{
	this->my_init();
}

Cwcscspn::~Cwcscspn()
{
}

size_t Cwcscspn::wcscspn_c(const wchar_t* s, const wchar_t* reject)
{
	return wcscspn(s, reject);
}

#ifndef WCSCSPN_TEST
#define WCSCSPN_TEST 0//1
#endif

#if WCSCSPN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCSPN_TEST\n\n";
	return 0;
}
#endif
