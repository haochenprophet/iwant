#include "k_symbol.h"
int CKsymbol::my_init(void *p)
{
	this->name = "Csymbol";
	this->alias = "symbol";
	return 0;
}

CKsymbol::CKsymbol()
{
	this->my_init();
}

int CKsymbol::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
