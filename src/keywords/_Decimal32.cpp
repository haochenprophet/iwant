#include "_Decimal32.h"
int C_Decimal32::my_init(void *p)
{
	this->name = "C_Decimal32";
	this->alias = "_Decimal32";
	return 0;
}

C_Decimal32::C_Decimal32()
{
	this->my_init();
}

int C_Decimal32::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
