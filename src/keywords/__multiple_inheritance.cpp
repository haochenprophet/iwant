#include "__multiple_inheritance.h"
int C__multiple_inheritance::my_init(void *p)
{
	this->name = "C__multiple_inheritance";
	this->alias = "__multiple_inheritance";
	return 0;
}

C__multiple_inheritance::C__multiple_inheritance()
{
	this->my_init();
}

int C__multiple_inheritance::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
