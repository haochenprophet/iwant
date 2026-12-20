#include "ulong.h"
int Culong::my_init(void *p)
{
	this->name = "Culong";
	this->alias = "ulong";
	return 0;
}

Culong::Culong()
{
	this->my_init();
}

int Culong::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
