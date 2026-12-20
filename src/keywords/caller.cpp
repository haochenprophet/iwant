#include "caller.h"
int Ccaller::my_init(void *p)
{
	this->name = "Ccaller";
	this->alias = "caller";
	return 0;
}

Ccaller::Ccaller()
{
	this->my_init();
}

int Ccaller::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
