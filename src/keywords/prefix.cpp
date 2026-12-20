#include "prefix.h"
int Cprefix::my_init(void *p)
{
	this->name = "Cprefix";
	this->alias = "prefix";
	return 0;
}

Cprefix::Cprefix()
{
	this->my_init();
}

int Cprefix::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
