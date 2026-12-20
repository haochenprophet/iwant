#include "_Alignof.h"
int C_Alignof::my_init(void *p)
{
	this->name = "C_Alignof";
	this->alias = "_Alignof";
	return 0;
}

C_Alignof::C_Alignof()
{
	this->my_init();
}

int C_Alignof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
