#include "k_protocol.h"
int CKprotocol::my_init(void *p)
{
	this->name = "Cprotocol";
	this->alias = "protocol";
	return 0;
}

CKprotocol::CKprotocol()
{
	this->my_init();
}

int CKprotocol::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
