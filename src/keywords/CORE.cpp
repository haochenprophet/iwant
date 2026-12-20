#include "CORE.h"
int CCORE::my_init(void *p)
{
	this->name = "CCORE";
	this->alias = "CORE";
	return 0;
}

CCORE::CCORE()
{
	this->my_init();
}

int CCORE::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
