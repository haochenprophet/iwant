#include "k_echo.h"
int CKecho::my_init(void *p)
{
	this->name = "Cecho";
	this->alias = "echo";
	return 0;
}

CKecho::CKecho()
{
	this->my_init();
}

int CKecho::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
