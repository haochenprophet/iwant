#include "unchecked.h"
int Cunchecked::my_init(void *p)
{
	this->name = "Cunchecked";
	this->alias = "unchecked";
	return 0;
}

Cunchecked::Cunchecked()
{
	this->my_init();
}

int Cunchecked::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
