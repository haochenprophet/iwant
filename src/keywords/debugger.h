#ifndef DEBUGGER_H
#define DEBUGGER_H

#include "keyword.h"

namespace n_debugger {
	class Cdebugger :public n_keyword::Ckeyword
	{
	public:
		Cdebugger();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_debugger;

#endif
