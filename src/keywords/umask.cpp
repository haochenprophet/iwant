#include "umask.h"
int Cumask::my_init(void *p)
{
	this->name = "Cumask";
	this->alias = "umask";
	return 0;
}

Cumask::Cumask()
{
	this->my_init();
}

int Cumask::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
