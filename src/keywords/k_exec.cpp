#include "k_exec.h"
int CKexec::my_init(void *p)
{
	this->name = "Cexec";
	this->alias = "exec";
	return 0;
}

CKexec::CKexec()
{
	this->my_init();
}

int CKexec::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
