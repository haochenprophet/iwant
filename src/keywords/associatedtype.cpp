#include "associatedtype.h"
int Cassociatedtype::my_init(void *p)
{
	this->name = "Cassociatedtype";
	this->alias = "associatedtype";
	return 0;
}

Cassociatedtype::Cassociatedtype()
{
	this->my_init();
}

int Cassociatedtype::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
