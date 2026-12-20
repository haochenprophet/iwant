#include "otherwise.h"
int Cotherwise::my_init(void *p)
{
	this->name = "Cotherwise";
	this->alias = "otherwise";
	return 0;
}

Cotherwise::Cotherwise()
{
	this->my_init();
}

int Cotherwise::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
