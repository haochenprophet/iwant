#ifndef __NOOP_H
#define __NOOP_H

#include "keyword.h"

namespace n___noop {
	class C__noop :public n_keyword::Ckeyword
	{
	public:
		C__noop();
		int my_init(void *p=nullptr);
	};
}

using namespace n___noop;

#endif
