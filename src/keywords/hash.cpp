#include "hash.h"
int Chash::my_init(void *p)
{
	this->name = "Chash";
	this->alias = "hash";
	return 0;
}

Chash::Chash()
{
	this->my_init();
}

int Chash::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
