#include "__noop.h"
int C__noop::my_init(void *p)
{
	this->name = "C__noop";
	this->alias = "__noop";
	return 0;
}

C__noop::C__noop()
{
	this->my_init();
}

int C__noop::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
