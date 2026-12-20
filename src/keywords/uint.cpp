#include "uint.h"
int Cuint::my_init(void *p)
{
	this->name = "Cuint";
	this->alias = "uint";
	return 0;
}

Cuint::Cuint()
{
	this->my_init();
}

int Cuint::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
