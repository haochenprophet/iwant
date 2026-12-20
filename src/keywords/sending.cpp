#include "sending.h"
int Csending::my_init(void *p)
{
	this->name = "Csending";
	this->alias = "sending";
	return 0;
}

Csending::Csending()
{
	this->my_init();
}

int Csending::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
