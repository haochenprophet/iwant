#include "_Thread_local.h"
int C_Thread_local::my_init(void *p)
{
	this->name = "C_Thread_local";
	this->alias = "_Thread_local";
	return 0;
}

C_Thread_local::C_Thread_local()
{
	this->my_init();
}

int C_Thread_local::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
