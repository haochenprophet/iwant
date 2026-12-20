#include "k__protocol.h"
int CK_protocol::my_init(void *p)
{
	this->name = "C_protocol";
	this->alias = "@protocol";
	return 0;
}

CK_protocol::CK_protocol()
{
	this->my_init();
}

int CK_protocol::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
