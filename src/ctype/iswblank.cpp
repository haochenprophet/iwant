#include "iswblank.h"
int Ciswblank::my_init(void *p)
{
	this->name = "Ciswblank";
	this->alias = "iswblank";
	return 0;
}

Ciswblank::Ciswblank()
{
	this->my_init();
}

Ciswblank::~Ciswblank()
{

}

int Ciswblank::iswblank_c(wint_t wc)
{
	return iswblank(wc);
}

#ifndef ISWBLANK_TEST
#define ISWBLANK_TEST 0//1
#endif

#if ISWBLANK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "ISWBLANK_TEST\n\n";

	return 0;
}
#endif 