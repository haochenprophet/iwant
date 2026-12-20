#include "exports.h"
int Cexports::my_init(void *p)
{
	this->name = "Cexports";
	this->alias = "exports";
	return 0;
}

Cexports::Cexports()
{
	this->my_init();
}

int Cexports::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
