#include "__DATA__.h"
int C__DATA__::my_init(void *p)
{
	this->name = "C__DATA__";
	this->alias = "__DATA__";
	return 0;
}

C__DATA__::C__DATA__()
{
	this->my_init();
}

int C__DATA__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
