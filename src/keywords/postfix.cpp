#include "postfix.h"
int Cpostfix::my_init(void *p)
{
	this->name = "Cpostfix";
	this->alias = "postfix";
	return 0;
}

Cpostfix::Cpostfix()
{
	this->my_init();
}

int Cpostfix::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
