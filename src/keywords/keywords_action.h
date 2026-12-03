#ifndef KEYWORDS_ACTION_H
#define KEYWORDS_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class KeywordsAtcionClass
{
	none,
	run,
};

enum class KeywordsAtcion
{
	run = BIT0,
	eval = BIT1,
	trace_run = BIT2,
	status = BIT3,
};

#include "object/object.h"

namespace n_keywords_action {
	class Ckeywords_action : public Object
	{
	public:
		Ckeywords_action();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ckeywords_action); }
	};
}

//CLI help text: defined here so keywords_action.i and other TUs share one copy.
#define KEYWORDS_RUN_HELP    "run <source> [knowledge.kdb] [--lang cpp|py] [--trace]"
#define KEYWORDS_EVAL_HELP   "eval \"<source text>\" [--lang cpp|py] [knowledge.kdb]"
#define KEYWORDS_TRACE_HELP  "trace <source> [knowledge.kdb] [--lang cpp|py]"
#define KEYWORDS_STATUS_HELP "status"

using namespace n_keywords_action;

#endif
