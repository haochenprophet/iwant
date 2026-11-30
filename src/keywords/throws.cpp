#include "throws.h"
int Cthrows::my_init(void *p)
{
	this->name = "Cthrows";
	this->alias = "throws";
	return 0;
}

Cthrows::Cthrows()
{
	this->my_init();
}

int Cthrows::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
