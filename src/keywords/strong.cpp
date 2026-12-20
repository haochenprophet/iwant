#include "strong.h"
int Cstrong::my_init(void *p)
{
	this->name = "Cstrong";
	this->alias = "strong";
	return 0;
}

Cstrong::Cstrong()
{
	this->my_init();
}

int Cstrong::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
