#include "signed.h"
int Csigned::my_init(void *p)
{
	this->name = "Csigned";
	this->alias = "signed";
	return 0;
}

Csigned::Csigned()
{
	this->my_init();
}

int Csigned::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
