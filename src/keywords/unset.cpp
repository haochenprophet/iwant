#include "unset.h"
int Cunset::my_init(void *p)
{
	this->name = "Cunset";
	this->alias = "unset";
	return 0;
}

Cunset::Cunset()
{
	this->my_init();
}

int Cunset::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
