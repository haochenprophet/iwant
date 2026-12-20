#include "subscript.h"
int Csubscript::my_init(void *p)
{
	this->name = "Csubscript";
	this->alias = "subscript";
	return 0;
}

Csubscript::Csubscript()
{
	this->my_init();
}

int Csubscript::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
