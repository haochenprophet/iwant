#include "__weak.h"
int C__weak::my_init(void *p)
{
	this->name = "C__weak";
	this->alias = "__weak";
	return 0;
}

C__weak::C__weak()
{
	this->my_init();
}

int C__weak::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
