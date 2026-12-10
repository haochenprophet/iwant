#include "strpbrk.h"
int Cstrpbrk::my_init(void *p)
{
	this->name = "Cstrpbrk";
	this->alias = "strpbrk";
	return 0;
}

Cstrpbrk::Cstrpbrk()
{
	this->my_init();
}

Cstrpbrk::~Cstrpbrk()
{

}

char* Cstrpbrk::strpbrk_c(const char* s, const char* accept)
{
	return const_cast<char*>(strpbrk(s, accept));
}

#ifndef STRPBRK_TEST
#define STRPBRK_TEST 0//1
#endif

#if STRPBRK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "STRPBRK_TEST\n\n";

	return 0;
}
#endif 