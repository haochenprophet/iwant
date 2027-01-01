#include "cwchar.h"
#include "wchar_g_code.i"

Cwchar::Cwchar()
{
	this->my_init();
}

Cwchar::~Cwchar()
{
}

int Cwchar::my_init(void *p)
{
	this->name = "Cwchar";
	this->alias = "wchar";
	return 0;
}

void Cwchar::add_global_objects(Object* p)
{
	wchar_add_objects(p);
}

#ifndef CWCHAR_TEST
#define CWCHAR_TEST 0//1
#endif

#if CWCHAR_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
