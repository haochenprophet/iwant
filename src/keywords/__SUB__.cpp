#include "__SUB__.h"
int C__SUB__::my_init(void *p)
{
	this->name = "C__SUB__";
	this->alias = "__SUB__";
	return 0;
}

C__SUB__::C__SUB__()
{
	this->my_init();
}

int C__SUB__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
