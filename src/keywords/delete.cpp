#include "delete.h"
#include "keyword_context.h"
int Cdelete::my_init(void *p)
{
	this->name = "Cdelete";
	this->alias = "delete";
	return 0;
}

Cdelete::Cdelete()
{
	this->my_init();
}

int Cdelete::execute(n_keyword::Ccontext *ctx)
{
	n_keyword::Cvalue v;

	if (!ctx) return -1;
	if (ctx->node_child_count() > 0) keyword_eval_child(ctx, 0, v);
	this->result = n_keyword::Cvalue::make_none();
	ctx->result = this->result;
	return 0;
}
