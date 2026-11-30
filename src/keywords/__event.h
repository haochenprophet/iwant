#ifndef __EVENT_H
#define __EVENT_H

#include "keyword.h"

namespace n___event {
	class C__event :public n_keyword::Ckeyword
	{
	public:
		C__event();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___event;

#endif
