#include "k___dir__.h"
int CK__dir__::my_init(void *p)
{
	this->name = "C__dir__";
	this->alias = "__dir__";
	return 0;
}

CK__dir__::CK__dir__()
{
	this->my_init();
}

int CK__dir__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
