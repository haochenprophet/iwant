#include "k_uuid.h"
int CKuuid::my_init(void *p)
{
	this->name = "Cuuid";
	this->alias = "uuid";
	return 0;
}

CKuuid::CKuuid()
{
	this->my_init();
}

int CKuuid::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
