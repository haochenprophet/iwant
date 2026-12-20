#include "override.h"
int Coverride::my_init(void *p)
{
	this->name = "Coverride";
	this->alias = "override";
	return 0;
}

Coverride::Coverride()
{
	this->my_init();
}

int Coverride::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
