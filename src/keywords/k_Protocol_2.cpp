#include "k_Protocol_2.h"
int CKProtocol::my_init(void *p)
{
	this->name = "CProtocol";
	this->alias = "Protocol";
	return 0;
}

CKProtocol::CKProtocol()
{
	this->my_init();
}

int CKProtocol::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
