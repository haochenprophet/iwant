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
