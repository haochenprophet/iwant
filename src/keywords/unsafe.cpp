#include "unsafe.h"
int Cunsafe::my_init(void *p)
{
	this->name = "Cunsafe";
	this->alias = "unsafe";
	return 0;
}

Cunsafe::Cunsafe()
{
	this->my_init();
}

int Cunsafe::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
