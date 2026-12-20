#include "__ENCODING__.h"
int C__ENCODING__::my_init(void *p)
{
	this->name = "C__ENCODING__";
	this->alias = "__ENCODING__";
	return 0;
}

C__ENCODING__::C__ENCODING__()
{
	this->my_init();
}

int C__ENCODING__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
