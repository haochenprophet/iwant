#include "select.h"
int Cselect::my_init(void *p)
{
	this->name = "Cselect";
	this->alias = "select";
	return 0;
}

Cselect::Cselect()
{
	this->my_init();
}

int Cselect::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
