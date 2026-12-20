#include "late.h"
int Clate::my_init(void *p)
{
	this->name = "Clate";
	this->alias = "late";
	return 0;
}

Clate::Clate()
{
	this->my_init();
}

int Clate::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
