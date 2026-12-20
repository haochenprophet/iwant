#include "NA_character_.h"
int CNA_character_::my_init(void *p)
{
	this->name = "CNA_character_";
	this->alias = "NA_character_";
	return 0;
}

CNA_character_::CNA_character_()
{
	this->my_init();
}

int CNA_character_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
