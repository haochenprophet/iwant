#include "_Noreturn.h"
int C_Noreturn::my_init(void *p)
{
	this->name = "C_Noreturn";
	this->alias = "_Noreturn";
	return 0;
}

C_Noreturn::C_Noreturn()
{
	this->my_init();
}

int C_Noreturn::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
