#include "k__fileID.h"
int CK_fileID::my_init(void *p)
{
	this->name = "C_fileID";
	this->alias = "#fileID";
	return 0;
}

CK_fileID::CK_fileID()
{
	this->my_init();
}

int CK_fileID::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
