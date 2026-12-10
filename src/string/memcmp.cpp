#include "memcmp.h"
int Cmemcmp::my_init(void *p)
{
	this->name = "Cmemcmp";
	this->alias = "memcmp";
	return 0;
}

Cmemcmp::Cmemcmp()
{
	this->my_init();
}

Cmemcmp::~Cmemcmp()
{

}

int Cmemcmp::memcmp_c(const void* s1, const void* s2, size_t n)
{
	return memcmp(s1, s2, n);
}

#ifndef MEMCMP_TEST
#define MEMCMP_TEST 0//1
#endif

#if MEMCMP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "MEMCMP_TEST\n\n";

	return 0;
}
#endif 