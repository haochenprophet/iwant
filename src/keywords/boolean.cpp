#include "boolean.h"
int Cboolean::my_init(void *p)
{
	this->name = "Cboolean";
	this->alias = "boolean";
	return 0;
}

Cboolean::Cboolean()
{
	this->my_init();
}

int Cboolean::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
