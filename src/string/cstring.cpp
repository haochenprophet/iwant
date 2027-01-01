#include "cstring.h"
#include "string_g_code.i"

Cstring::Cstring()
{
	this->my_init();
}

Cstring::~Cstring()
{
}

int Cstring::my_init(void *p)
{
	this->name = "Cstring";
	this->alias = "string";
	return 0;
}

void Cstring::add_global_objects(Object* p)
{
	string_add_objects(p);
}

#ifndef CSTRING_TEST
#define CSTRING_TEST 0//1
#endif

#if CSTRING_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
