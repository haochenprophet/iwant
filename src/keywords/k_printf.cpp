#include "k_printf.h"
int CKprintf::my_init(void *p)
{
	this->name = "Cprintf";
	this->alias = "printf";
	return 0;
}

CKprintf::CKprintf()
{
	this->my_init();
}

int CKprintf::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
