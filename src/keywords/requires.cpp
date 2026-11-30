#include "requires.h"
int Crequires::my_init(void *p)
{
	this->name = "Crequires";
	this->alias = "requires";
	return 0;
}

Crequires::Crequires()
{
	this->my_init();
}

int Crequires::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
