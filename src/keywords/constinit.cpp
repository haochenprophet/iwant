#include "constinit.h"
int Cconstinit::my_init(void *p)
{
	this->name = "Cconstinit";
	this->alias = "constinit";
	return 0;
}

Cconstinit::Cconstinit()
{
	this->my_init();
}

int Cconstinit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
