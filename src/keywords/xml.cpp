#include "xml.h"

Cxml::Cxml()
{
	this->name = "Cxml";
	this->alias = "xml";
}

int Cxml::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
