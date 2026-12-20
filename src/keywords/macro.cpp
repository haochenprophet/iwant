#include "macro.h"
int Cmacro::my_init(void *p)
{
	this->name = "Cmacro";
	this->alias = "macro";
	return 0;
}

Cmacro::Cmacro()
{
	this->my_init();
}

int Cmacro::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
