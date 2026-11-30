#include "float.h"
int Cfloat::my_init(void *p)
{
	this->name = "Cfloat";
	this->alias = "float";
	return 0;
}

Cfloat::Cfloat()
{
	this->my_init();
}

int Cfloat::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
