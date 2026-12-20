#include "shift.h"
int Cshift::my_init(void *p)
{
	this->name = "Cshift";
	this->alias = "shift";
	return 0;
}

Cshift::Cshift()
{
	this->my_init();
}

int Cshift::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
