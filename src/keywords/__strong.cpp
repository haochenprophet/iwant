#include "__strong.h"
int C__strong::my_init(void *p)
{
	this->name = "C__strong";
	this->alias = "__strong";
	return 0;
}

C__strong::C__strong()
{
	this->my_init();
}

int C__strong::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
