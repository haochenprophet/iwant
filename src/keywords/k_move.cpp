#include "k_move.h"
int CKmove::my_init(void *p)
{
	this->name = "Cmove";
	this->alias = "move";
	return 0;
}

CKmove::CKmove()
{
	this->my_init();
}

int CKmove::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
