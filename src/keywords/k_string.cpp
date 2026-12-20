#include "k_string.h"
int CKstring::my_init(void *p)
{
	this->name = "Cstring";
	this->alias = "string";
	return 0;
}

CKstring::CKstring()
{
	this->my_init();
}

int CKstring::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
