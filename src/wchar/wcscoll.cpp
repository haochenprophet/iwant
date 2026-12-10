#include "wcscoll.h"
int Cwcscoll::my_init(void *p)
{
	this->name = "Cwcscoll";
	this->alias = "wcscoll";
	return 0;
}

Cwcscoll::Cwcscoll()
{
	this->my_init();
}

Cwcscoll::~Cwcscoll()
{
}

int Cwcscoll::wcscoll_c(const wchar_t* s1, const wchar_t* s2)
{
	return wcscoll(s1, s2);
}

#ifndef WCSCOLL_TEST
#define WCSCOLL_TEST 0//1
#endif

#if WCSCOLL_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSCOLL_TEST\n\n";
	return 0;
}
#endif
