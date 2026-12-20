#include "_BitInt.h"
int C_BitInt::my_init(void *p)
{
	this->name = "C_BitInt";
	this->alias = "_BitInt";
	return 0;
}

C_BitInt::C_BitInt()
{
	this->my_init();
}

int C_BitInt::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
