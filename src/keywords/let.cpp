#include "let.h"
int Clet::my_init(void *p)
{
	this->name = "Clet";
	this->alias = "let";
	return 0;
}

Clet::Clet()
{
	this->my_init();
}

int Clet::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
