#include "__except.h"
int C__except::my_init(void *p)
{
	this->name = "C__except";
	this->alias = "__except";
	return 0;
}

C__except::C__except()
{
	this->my_init();
}

int C__except::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
