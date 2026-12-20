#include "state.h"
int Cstate::my_init(void *p)
{
	this->name = "Cstate";
	this->alias = "state";
	return 0;
}

Cstate::Cstate()
{
	this->my_init();
}

int Cstate::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
