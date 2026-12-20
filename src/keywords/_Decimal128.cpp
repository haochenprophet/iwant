#include "_Decimal128.h"
int C_Decimal128::my_init(void *p)
{
	this->name = "C_Decimal128";
	this->alias = "_Decimal128";
	return 0;
}

C_Decimal128::C_Decimal128()
{
	this->my_init();
}

int C_Decimal128::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
