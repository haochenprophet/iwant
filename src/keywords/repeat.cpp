#include "repeat.h"
int Crepeat::my_init(void *p)
{
	this->name = "Crepeat";
	this->alias = "repeat";
	return 0;
}

Crepeat::Crepeat()
{
	this->my_init();
}

int Crepeat::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
