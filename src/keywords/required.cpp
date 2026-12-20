#include "required.h"
int Crequired::my_init(void *p)
{
	this->name = "Crequired";
	this->alias = "required";
	return 0;
}

Crequired::Crequired()
{
	this->my_init();
}

int Crequired::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
