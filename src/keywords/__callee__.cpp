#include "__callee__.h"
int C__callee__::my_init(void *p)
{
	this->name = "C__callee__";
	this->alias = "__callee__";
	return 0;
}

C__callee__::C__callee__()
{
	this->my_init();
}

int C__callee__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
