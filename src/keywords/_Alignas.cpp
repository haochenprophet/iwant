#include "_Alignas.h"
int C_Alignas::my_init(void *p)
{
	this->name = "C_Alignas";
	this->alias = "_Alignas";
	return 0;
}

C_Alignas::C_Alignas()
{
	this->my_init();
}

int C_Alignas::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
