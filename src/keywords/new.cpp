#include "new.h"

Cnew::Cnew()
{
	this->name = "Cnew";
	this->alias = "new";
}

int Cnew::func(void *p)//p->in --want new size  out ,is *// 
{
	Cparameter *pm=(Cparameter *)p;//pm->size ==new size;

	try{
		pm->out =(void *)new char[pm->size_in];//
	}
	catch(...)//fail
	{
		pm->out=nullptr;
		return 0;
	}

	return pm->size_in;
}

int Cnew::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
