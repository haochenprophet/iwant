#include "concept.h"
int Cconcept::my_init(void *p)
{
	this->name = "Cconcept";
	this->alias = "concept";
	return 0;
}

Cconcept::Cconcept()
{
	this->my_init();
}

int Cconcept::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
