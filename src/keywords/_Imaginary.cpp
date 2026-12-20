#include "_Imaginary.h"
int C_Imaginary::my_init(void *p)
{
	this->name = "C_Imaginary";
	this->alias = "_Imaginary";
	return 0;
}

C_Imaginary::C_Imaginary()
{
	this->my_init();
}

int C_Imaginary::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
