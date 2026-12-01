#include "foreach.h"
#include "keyword_context.h"
int Cforeach::my_init(void *p)
{
	this->name = "Cforeach";
	this->alias = "foreach";
	return 0;
}

Cforeach::Cforeach()
{
	this->my_init();
}

int Cforeach::execute(n_keyword::Ccontext *ctx)
{
	n_keyword::Cvalue array;
	int i;
	int count = 0;

	if (!ctx) return -1;
	if (0 != keyword_eval_child(ctx, 0, array)) return 1;
	if (array.kind != n_keyword::ValueKind::array) return ctx->error("foreach expects array");
	for (i = 0; i < (int)array.items.size(); ++i)
	{
		ctx->declare(ctx->node_value(), array.items[(size_t)i]);
		if (0 != keyword_exec_child(ctx, 1)) return 1;
		if (ctx->control == n_keyword::ControlFlow::break_)
		{
			ctx->reset_control();
			break;
		}
		if (ctx->control == n_keyword::ControlFlow::continue_)
		{
			ctx->reset_control();
			continue;
		}
		if (ctx->control == n_keyword::ControlFlow::return_ ||
			ctx->control == n_keyword::ControlFlow::error) return 1;
		++count;
	}
	this->result = n_keyword::Cvalue::make_int(count);
	ctx->result = this->result;
	return 0;
}
