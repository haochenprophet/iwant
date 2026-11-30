#include "while.h"
#include "keyword_context.h"
int Cwhile::my_init(void *p)
{
	this->name = "Cwhile";
	this->alias = "while";
	return 0;
}

Cwhile::Cwhile()
{
	this->my_init();
}

int Cwhile::execute(n_keyword::Ccontext *ctx)
{
	long long loops = 0;

	if (!ctx) return -1;
	this->result = Cvalue::make_none();
	while (!ctx->stopped())
	{
		Cvalue cond;
		if (0 != keyword_eval_child(ctx, 0, cond)) return 1;
		if (!cond.as_bool()) break;
		if (0 != keyword_exec_child(ctx, 1)) return 1;
		++loops;
		if (ctx->control == ControlFlow::break_)
		{
			ctx->reset_control();
			break;
		}
		if (ctx->control == ControlFlow::continue_)
		{
			ctx->reset_control();
			continue;
		}
		if (ctx->stopped()) break;
		if (loops > 1000000) return ctx->error("loop budget exceeded");
	}
	this->result = Cvalue::make_int(loops);
	ctx->result = this->result;
	return 0;
}
