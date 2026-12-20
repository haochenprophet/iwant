#include "dynamic.h"
int Cdynamic::my_init(void *p)
{
	this->name = "Cdynamic";
	this->alias = "dynamic";
	return 0;
}

Cdynamic::Cdynamic()
{
	this->my_init();
}

int Cdynamic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
