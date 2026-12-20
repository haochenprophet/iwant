#include "async.h"
int Casync::my_init(void *p)
{
	this->name = "Casync";
	this->alias = "async";
	return 0;
}

Casync::Casync()
{
	this->my_init();
}

int Casync::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
