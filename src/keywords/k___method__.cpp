#include "k___method__.h"
int CK__method__::my_init(void *p)
{
	this->name = "C__method__";
	this->alias = "__method__";
	return 0;
}

CK__method__::CK__method__()
{
	this->my_init();
}

int CK__method__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
