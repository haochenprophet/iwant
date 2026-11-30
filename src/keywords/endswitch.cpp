#include "endswitch.h"
int Cendswitch::my_init(void *p)
{
	this->name = "Cendswitch";
	this->alias = "endswitch";
	return 0;
}

Cendswitch::Cendswitch()
{
	this->my_init();
}

int Cendswitch::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
