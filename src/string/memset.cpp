#include "memset.h"
int Cmemset::my_init(void *p)
{
	this->name = "Cmemset";
	this->alias = "memset";
	return 0;
}

Cmemset::Cmemset()
{
	this->my_init();
}

Cmemset::~Cmemset()
{

}

void* Cmemset::memset_c(void* s, int c, size_t n)
{
	return memset(s, c, n);
}

#ifndef MEMSET_TEST
#define MEMSET_TEST 0//1
#endif

#if MEMSET_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "MEMSET_TEST\n\n";

	return 0;
}
#endif 