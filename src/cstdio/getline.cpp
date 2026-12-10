#include "getline.h"
#include "getdelim.h"
#include <stdarg.h>


int Cgetline::my_init(void *p)
{
	this->name = "Cgetline";
	this->alias = "getline";
	return 0;
}

Cgetline::Cgetline()
{
	this->my_init();
}

Cgetline::~Cgetline()
{

}

long long Cgetline::getline_c(char** lineptr, size_t* n, FILE* stream)
{
	return Cgetdelim::getdelim_c(lineptr, n, '\n', stream);
}

#ifndef GETLINE_TEST
#define GETLINE_TEST 0//1
#endif

#if GETLINE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETLINE_TEST\n\n";

	return 0;
}
#endif
