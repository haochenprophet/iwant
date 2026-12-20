#include "to.h"
int Cto::my_init(void *p)
{
	this->name = "Cto";
	this->alias = "to";
	return 0;
}

Cto::Cto()
{
	this->my_init();
}

int Cto::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
