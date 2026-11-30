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

using namespace n_keywords_action;

#endif
