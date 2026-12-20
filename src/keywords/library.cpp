#include "library.h"
int Clibrary::my_init(void *p)
{
	this->name = "Clibrary";
	this->alias = "library";
	return 0;
}

Clibrary::Clibrary()
{
	this->my_init();
}

int Clibrary::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
