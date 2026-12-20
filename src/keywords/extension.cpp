#include "extension.h"
int Cextension::my_init(void *p)
{
	this->name = "Cextension";
	this->alias = "extension";
	return 0;
}

Cextension::Cextension()
{
	this->my_init();
}

int Cextension::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
