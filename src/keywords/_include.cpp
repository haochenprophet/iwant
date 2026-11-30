#include "_include.h"
int C_include::my_init(void *p)
{
	this->name = "C_include";
	this->alias = "_include";
	return 0;
}

C_include::C_include()
{
	this->my_init();
}

int C_include::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
