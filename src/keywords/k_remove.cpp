#include "k_remove.h"
int CKremove::my_init(void *p)
{
	this->name = "Cremove";
	this->alias = "remove";
	return 0;
}

CKremove::CKremove()
{
	this->my_init();
}

int CKremove::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
