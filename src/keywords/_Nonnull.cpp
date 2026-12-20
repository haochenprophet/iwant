#include "_Nonnull.h"
int C_Nonnull::my_init(void *p)
{
	this->name = "C_Nonnull";
	this->alias = "_Nonnull";
	return 0;
}

C_Nonnull::C_Nonnull()
{
	this->my_init();
}

int C_Nonnull::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
