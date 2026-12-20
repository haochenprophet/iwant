#include "autoreleasing.h"
int Cautoreleasing::my_init(void *p)
{
	this->name = "Cautoreleasing";
	this->alias = "autoreleasing";
	return 0;
}

Cautoreleasing::Cautoreleasing()
{
	this->my_init();
}

int Cautoreleasing::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
