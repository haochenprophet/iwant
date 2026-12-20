#include "infix.h"
int Cinfix::my_init(void *p)
{
	this->name = "Cinfix";
	this->alias = "infix";
	return 0;
}

Cinfix::Cinfix()
{
	this->my_init();
}

int Cinfix::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
