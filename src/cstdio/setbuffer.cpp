#include "setbuffer.h"
#include <stdarg.h>


int Csetbuffer::my_init(void *p)
{
	this->name = "Csetbuffer";
	this->alias = "setbuffer";
	return 0;
}

Csetbuffer::Csetbuffer()
{
	this->my_init();
}

Csetbuffer::~Csetbuffer()
{

}

void Csetbuffer::setbuffer_c(FILE* stream, char* buffer, size_t size)
{
	setvbuf(stream, buffer, _IOFBF, size);
}

#ifndef SETBUFFER_TEST
#define SETBUFFER_TEST 0//1
#endif

#if SETBUFFER_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "SETBUFFER_TEST\n\n";

	return 0;
}
#endif
