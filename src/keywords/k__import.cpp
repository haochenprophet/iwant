#include "k__import.h"
int CK_import::my_init(void *p)
{
	this->name = "C_import";
	this->alias = "@import";
	return 0;
}

CK_import::CK_import()
{
	this->my_init();
}

int CK_import::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
