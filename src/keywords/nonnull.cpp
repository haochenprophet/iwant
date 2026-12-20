#include "nonnull.h"
int Cnonnull::my_init(void *p)
{
	this->name = "Cnonnull";
	this->alias = "nonnull";
	return 0;
}

Cnonnull::Cnonnull()
{
	this->my_init();
}

int Cnonnull::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
