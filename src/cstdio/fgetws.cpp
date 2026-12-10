#include "fgetws.h"
#include <stdarg.h>
#include <wchar.h>

int Cfgetws::my_init(void *p)
{
	this->name = "Cfgetws";
	this->alias = "fgetws";
	return 0;
}

Cfgetws::Cfgetws()
{
	this->my_init();
}

Cfgetws::~Cfgetws()
{

}

wchar_t* Cfgetws::fgetws_c(wchar_t* str, int num, FILE* stream)
{
	return fgetws(str, num, stream);
}

#ifndef FGETWS_TEST
#define FGETWS_TEST 0//1
#endif

#if FGETWS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "FGETWS_TEST\n\n";

	return 0;
}
#endif
