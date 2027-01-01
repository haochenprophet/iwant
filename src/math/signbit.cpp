#include "signbit.h"
int Csignbit::my_init(void *p)
{
	this->name = "Csignbit";
	this->alias = "signbit";
	return 0;
}

Csignbit::Csignbit()
{
	this->my_init();
}

Csignbit::~Csignbit()
{

}
int Csignbit::signbit_c(float x)
{
	return std::signbit(x);
}
int Csignbit::signbit_c(double x)
{
	return std::signbit(x);
}
int Csignbit::signbit_c(long double x)
{
	return std::signbit(x);
}
#ifndef SIGNBIT_TEST
#define SIGNBIT_TEST 0//1
#endif

#if SIGNBIT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
