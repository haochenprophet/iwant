#include "native.h"
int Cnative::my_init(void *p)
{
	this->name = "Cnative";
	this->alias = "native";
	return 0;
}

Cnative::Cnative()
{
	this->my_init();
}

int Cnative::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
