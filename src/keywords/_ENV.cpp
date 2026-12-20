#include "_ENV.h"
int C_ENV::my_init(void *p)
{
	this->name = "C_ENV";
	this->alias = "_ENV";
	return 0;
}

C_ENV::C_ENV()
{
	this->my_init();
}

int C_ENV::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
