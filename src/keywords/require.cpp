#include "require.h"
int Crequire::my_init(void *p)
{
	this->name = "Crequire";
	this->alias = "require";
	return 0;
}

Crequire::Crequire()
{
	this->my_init();
}

int Crequire::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
