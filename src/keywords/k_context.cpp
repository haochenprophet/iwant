#include "k_context.h"
int CKcontext::my_init(void *p)
{
	this->name = "Ccontext";
	this->alias = "context";
	return 0;
}

CKcontext::CKcontext()
{
	this->my_init();
}

int CKcontext::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
