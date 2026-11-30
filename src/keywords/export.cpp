#include "export.h"
int Cexport::my_init(void *p)
{
	this->name = "Cexport";
	this->alias = "export";
	return 0;
}

Cexport::Cexport()
{
	this->my_init();
}

int Cexport::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
