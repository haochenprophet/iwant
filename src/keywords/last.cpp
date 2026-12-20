#include "last.h"
int Clast::my_init(void *p)
{
	this->name = "Clast";
	this->alias = "last";
	return 0;
}

Clast::Clast()
{
	this->my_init();
}

int Clast::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
