#include "sinh.h"
int Csinh::my_init(void *p)
{
	this->name = "Csinh";
	this->alias = "sinh";
	return 0;
}

Csinh::Csinh()
{
	this->my_init();
}

Csinh::~Csinh()
{

}
double Csinh::sinh_c(double x)
{
	return sinh(x);
}

float Csinh::sinhf_c(float x)
{
	return sinhf(x);
}

long double Csinh::sinhl_c(long double x)
{
	return sinhl(x);
}
#ifndef SINH_TEST
#define SINH_TEST 0//1
#endif

#if SINH_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "SINH_TEST\n\n";

	return 0;
}
#endif 