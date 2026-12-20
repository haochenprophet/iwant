#include "_Generic.h"
int C_Generic::my_init(void *p)
{
	this->name = "C_Generic";
	this->alias = "_Generic";
	return 0;
}

C_Generic::C_Generic()
{
	this->my_init();
}

int C_Generic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
