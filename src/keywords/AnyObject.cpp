#include "AnyObject.h"
int CAnyObject::my_init(void *p)
{
	this->name = "CAnyObject";
	this->alias = "AnyObject";
	return 0;
}

CAnyObject::CAnyObject()
{
	this->my_init();
}

int CAnyObject::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
