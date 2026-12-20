#include "_Bool.h"
int C_Bool::my_init(void *p)
{
	this->name = "C_Bool";
	this->alias = "_Bool";
	return 0;
}

C_Bool::C_Bool()
{
	this->my_init();
}

int C_Bool::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
