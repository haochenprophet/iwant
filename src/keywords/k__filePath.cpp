#include "k__filePath.h"
int CK_filePath::my_init(void *p)
{
	this->name = "C_filePath";
	this->alias = "#filePath";
	return 0;
}

CK_filePath::CK_filePath()
{
	this->my_init();
}

int CK_filePath::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
