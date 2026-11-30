#include "do.h"
#include "keyword_context.h"
int Cdo::my_init(void *p)
{
	this->name = "Cdo";
	this->alias = "do";
	return 0;
}

Cdo::Cdo()
{
	this->my_init();
}

int Cdo::execute(n_keyword::Ccontext *ctx)
{
	long long loops = 0;

	if (!ctx) return -1;
	this->result = Cvalue::make_none();
	do
	{
		Cvalue cond;
		if (0 != keyword_exec_child(ctx, 0)) return 1;
		++loops;
		if (ctx->control == ControlFlow::break_)
		{
			ctx->reset_control();
			break;
		}
		if (ctx->control == ControlFlow::continue_) ctx->reset_control();
		if (ctx->stopped()) break;
		if (0 != keyword_eval_child(ctx, 1, cond)) return 1;
		if (!cond.as_bool()) break;
		if (loops > 1000000) return ctx->error("loop budget exceeded");
	} while (true);
	this->result = Cvalue::make_int(loops);
	ctx->result = this->result;
	return 0;
}
