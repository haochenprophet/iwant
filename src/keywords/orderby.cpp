#include "orderby.h"
int Corderby::my_init(void *p)
{
	this->name = "Corderby";
	this->alias = "orderby";
	return 0;
}

Corderby::Corderby()
{
	this->my_init();
}

int Corderby::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
