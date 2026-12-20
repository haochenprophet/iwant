#include "borrowing.h"
int Cborrowing::my_init(void *p)
{
	this->name = "Cborrowing";
	this->alias = "borrowing";
	return 0;
}

Cborrowing::Cborrowing()
{
	this->my_init();
}

int Cborrowing::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
