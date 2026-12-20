#include "descending.h"
int Cdescending::my_init(void *p)
{
	this->name = "Cdescending";
	this->alias = "descending";
	return 0;
}

Cdescending::Cdescending()
{
	this->my_init();
}

int Cdescending::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
