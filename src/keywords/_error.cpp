#include "_error.h"
int C_error::my_init(void *p)
{
	this->name = "C_error";
	this->alias = "_error";
	return 0;
}

C_error::C_error()
{
	this->my_init();
}

int C_error::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
