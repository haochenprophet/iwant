#include "__attribute__.h"
int C__attribute__::my_init(void *p)
{
	this->name = "C__attribute__";
	this->alias = "__attribute__";
	return 0;
}

C__attribute__::C__attribute__()
{
	this->my_init();
}

int C__attribute__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
