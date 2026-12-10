#include "putw.h"
#include <stdarg.h>


int Cputw::my_init(void *p)
{
	this->name = "Cputw";
	this->alias = "putw";
	return 0;
}

Cputw::Cputw()
{
	this->my_init();
}

Cputw::~Cputw()
{

}

int Cputw::putw_c(int w, FILE* stream)
{
	if (fwrite(&w, sizeof(w), 1, stream) != 1) return EOF;
	return 0;
}

#ifndef PUTW_TEST
#define PUTW_TEST 0//1
#endif

#if PUTW_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "PUTW_TEST\n\n";

	return 0;
}
#endif
