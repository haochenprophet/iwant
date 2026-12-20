#include "_Decimal64.h"
int C_Decimal64::my_init(void *p)
{
	this->name = "C_Decimal64";
	this->alias = "_Decimal64";
	return 0;
}

C_Decimal64::C_Decimal64()
{
	this->my_init();
}

int C_Decimal64::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
