#include "decimal.h"
int Cdecimal::my_init(void *p)
{
	this->name = "Cdecimal";
	this->alias = "decimal";
	return 0;
}

Cdecimal::Cdecimal()
{
	this->my_init();
}

int Cdecimal::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
