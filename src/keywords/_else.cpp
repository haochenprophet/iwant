#include "_else.h"
int C_else::my_init(void *p)
{
	this->name = "C_else";
	this->alias = "_else";
	return 0;
}

C_else::C_else()
{
	this->my_init();
}

int C_else::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
