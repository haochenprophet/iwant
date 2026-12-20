#include "nullable.h"
int Cnullable::my_init(void *p)
{
	this->name = "Cnullable";
	this->alias = "nullable";
	return 0;
}

Cnullable::Cnullable()
{
	this->my_init();
}

int Cnullable::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
