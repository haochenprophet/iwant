#include "__PACKAGE__.h"
int C__PACKAGE__::my_init(void *p)
{
	this->name = "C__PACKAGE__";
	this->alias = "__PACKAGE__";
	return 0;
}

C__PACKAGE__::C__PACKAGE__()
{
	this->my_init();
}

int C__PACKAGE__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
