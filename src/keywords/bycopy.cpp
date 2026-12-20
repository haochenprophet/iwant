#include "bycopy.h"
int Cbycopy::my_init(void *p)
{
	this->name = "Cbycopy";
	this->alias = "bycopy";
	return 0;
}

Cbycopy::Cbycopy()
{
	this->my_init();
}

int Cbycopy::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
