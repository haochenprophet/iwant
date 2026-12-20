#include "_Atomic.h"
int C_Atomic::my_init(void *p)
{
	this->name = "C_Atomic";
	this->alias = "_Atomic";
	return 0;
}

C_Atomic::C_Atomic()
{
	this->my_init();
}

int C_Atomic::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
