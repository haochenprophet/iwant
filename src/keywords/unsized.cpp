#include "unsized.h"
int Cunsized::my_init(void *p)
{
	this->name = "Cunsized";
	this->alias = "unsized";
	return 0;
}

Cunsized::Cunsized()
{
	this->my_init();
}

int Cunsized::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
