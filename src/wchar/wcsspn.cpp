#include "wcsspn.h"
int Cwcsspn::my_init(void *p)
{
	this->name = "Cwcsspn";
	this->alias = "wcsspn";
	return 0;
}

Cwcsspn::Cwcsspn()
{
	this->my_init();
}

Cwcsspn::~Cwcsspn()
{
}

size_t Cwcsspn::wcsspn_c(const wchar_t* s, const wchar_t* accept)
{
	return wcsspn(s, accept);
}

#ifndef WCSSPN_TEST
#define WCSSPN_TEST 0//1
#endif

#if WCSSPN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSSPN_TEST\n\n";
	return 0;
}
#endif
