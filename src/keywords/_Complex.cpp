#include "_Complex.h"
int C_Complex::my_init(void *p)
{
	this->name = "C_Complex";
	this->alias = "_Complex";
	return 0;
}

C_Complex::C_Complex()
{
	this->my_init();
}

int C_Complex::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
