#include "k_exit.h"
int CKexit::my_init(void *p)
{
	this->name = "Cexit";
	this->alias = "exit";
	return 0;
}

CKexit::CKexit()
{
	this->my_init();
}

int CKexit::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
