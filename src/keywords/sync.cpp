#include "sync.h"
int Csync::my_init(void *p)
{
	this->name = "Csync";
	this->alias = "sync";
	return 0;
}

Csync::Csync()
{
	this->my_init();
}

int Csync::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
