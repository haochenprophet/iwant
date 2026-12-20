#include "bigint.h"
int Cbigint::my_init(void *p)
{
	this->name = "Cbigint";
	this->alias = "bigint";
	return 0;
}

Cbigint::Cbigint()
{
	this->my_init();
}

int Cbigint::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
