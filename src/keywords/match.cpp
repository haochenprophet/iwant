#include "match.h"
int Cmatch::my_init(void *p)
{
	this->name = "Cmatch";
	this->alias = "match";
	return 0;
}

Cmatch::Cmatch()
{
	this->my_init();
}

int Cmatch::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
