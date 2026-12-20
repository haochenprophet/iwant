#include "forSome.h"
int CforSome::my_init(void *p)
{
	this->name = "CforSome";
	this->alias = "forSome";
	return 0;
}

CforSome::CforSome()
{
	this->my_init();
}

int CforSome::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
