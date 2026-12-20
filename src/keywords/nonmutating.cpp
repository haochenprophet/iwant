#include "nonmutating.h"
int Cnonmutating::my_init(void *p)
{
	this->name = "Cnonmutating";
	this->alias = "nonmutating";
	return 0;
}

Cnonmutating::Cnonmutating()
{
	this->my_init();
}

int Cnonmutating::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
