#include "setlinebuf.h"
#include <stdarg.h>


int Csetlinebuf::my_init(void *p)
{
	this->name = "Csetlinebuf";
	this->alias = "setlinebuf";
	return 0;
}

Csetlinebuf::Csetlinebuf()
{
	this->my_init();
}

Csetlinebuf::~Csetlinebuf()
{

}

void Csetlinebuf::setlinebuf_c(FILE* stream)
{
	setvbuf(stream, nullptr, _IOLBF, 0);
}

#ifndef SETLINEBUF_TEST
#define SETLINEBUF_TEST 0//1
#endif

#if SETLINEBUF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "SETLINEBUF_TEST\n\n";

	return 0;
}
#endif
