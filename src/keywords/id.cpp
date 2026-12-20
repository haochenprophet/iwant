#include "id.h"
int Cid::my_init(void *p)
{
	this->name = "Cid";
	this->alias = "id";
	return 0;
}

Cid::Cid()
{
	this->my_init();
}

int Cid::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
