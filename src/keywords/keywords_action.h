#ifndef INTERPRET_ACTION_H
#define INTERPRET_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class InterpretAtcionClass
{
	none,
	run,
};

enum class InterpretAtcion
{
	run = BIT0,
	eval = BIT1,
	trace_run = BIT2,
	status = BIT3,
};

#include "object/object.h"

namespace n_interpret_action {
	class Cinterpret_action : public Object
	{
	public:
		Cinterpret_action();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Cinterpret_action); }
	};
}

using namespace n_interpret_action;

#endif
