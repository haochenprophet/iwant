#include "k__sourceLocation.h"
int CK_sourceLocation::my_init(void *p)
{
	this->name = "C_sourceLocation";
	this->alias = "#sourceLocation";
	return 0;
}

CK_sourceLocation::CK_sourceLocation()
{
	this->my_init();
}

int CK_sourceLocation::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
