#include "k_die.h"
int CKdie::my_init(void *p)
{
	this->name = "Cdie";
	this->alias = "die";
	return 0;
}

CKdie::CKdie()
{
	this->my_init();
}

int CKdie::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_function(this, ctx);
}
