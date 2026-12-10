#include "getw.h"
#include <stdarg.h>


int Cgetw::my_init(void *p)
{
	this->name = "Cgetw";
	this->alias = "getw";
	return 0;
}

Cgetw::Cgetw()
{
	this->my_init();
}

Cgetw::~Cgetw()
{

}

int Cgetw::getw_c(FILE* stream)
{
	int w;

	if (fread(&w, sizeof(w), 1, stream) != 1) return EOF;
	return w;
}

#ifndef GETW_TEST
#define GETW_TEST 0//1
#endif

#if GETW_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETW_TEST\n\n";

	return 0;
}
#endif
