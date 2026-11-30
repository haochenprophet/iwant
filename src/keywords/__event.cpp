#include "__event.h"
int C__event::my_init(void *p)
{
	this->name = "C__event";
	this->alias = "__event";
	return 0;
}

C__event::C__event()
{
	this->my_init();
}

int C__event::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
