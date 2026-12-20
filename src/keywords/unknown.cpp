#include "unknown.h"
int Cunknown::my_init(void *p)
{
	this->name = "Cunknown";
	this->alias = "unknown";
	return 0;
}

Cunknown::Cunknown()
{
	this->my_init();
}

int Cunknown::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
