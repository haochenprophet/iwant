#ifndef EVENT_H
#define EVENT_H

#include "keyword.h"

namespace n_event {
	class Cevent :public n_keyword::Ckeyword
	{
	public:
		Cevent();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_event;

#endif
