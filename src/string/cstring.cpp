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
