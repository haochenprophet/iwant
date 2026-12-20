#include "k_END.h"
int CKEND::my_init(void *p)
{
	this->name = "CEND";
	this->alias = "END";
	return 0;
}

CKEND::CKEND()
{
	this->my_init();
}

int CKEND::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
