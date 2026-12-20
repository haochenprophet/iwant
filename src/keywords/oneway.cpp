#include "oneway.h"
int Coneway::my_init(void *p)
{
	this->name = "Coneway";
	this->alias = "oneway";
	return 0;
}

Coneway::Coneway()
{
	this->my_init();
}

int Coneway::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
