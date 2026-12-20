#include "mutating.h"
int Cmutating::my_init(void *p)
{
	this->name = "Cmutating";
	this->alias = "mutating";
	return 0;
}

Cmutating::Cmutating()
{
	this->my_init();
}

int Cmutating::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
