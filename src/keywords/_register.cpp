#include "_register.h"
int C_register::my_init(void *p)
{
	this->name = "Cregister";
	this->alias = "register";//note refer: src/register.cpp
	return 0;
}

C_register::C_register()
{
	this->my_init();
}

int C_register::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
