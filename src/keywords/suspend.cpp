#include "suspend.h"
int Csuspend::my_init(void *p)
{
	this->name = "Csuspend";
	this->alias = "suspend";
	return 0;
}

Csuspend::Csuspend()
{
	this->my_init();
}

int Csuspend::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
