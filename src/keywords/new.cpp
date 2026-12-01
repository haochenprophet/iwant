#include "new.h"
#include "keyword_context.h"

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
	n_keyword::Cvalue v;
	std::string type;

	if (!ctx) return -1;
	type = ctx->node_value();
	if (ctx->has_class(type))
	{
		v = ctx->make_object(type);
	}
	else if (type == "float" || type == "double" || type == "real") v = n_keyword::Cvalue::make_real(0.0);
	else if (type == "bool" || type == "boolean") v = n_keyword::Cvalue::make_bool(false);
	else if (type == "string" || type == "char") v = n_keyword::Cvalue::make_string("");
	else v = n_keyword::Cvalue::make_int(0);
	if (!ctx->has_class(type) && ctx->node_child_count() > 0)
	{
		n_keyword::Cvalue init;
		if (0 == keyword_eval_child(ctx, 0, init)) v = init;
	}
	this->result = v;
	ctx->result = v;
	return 0;
}
