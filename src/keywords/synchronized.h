#ifndef SYNCHRONIZED_H
#define SYNCHRONIZED_H

#include "keyword.h"

namespace n_synchronized {
	class Csynchronized :public n_keyword::Ckeyword
	{
	public:
		Csynchronized();
		int my_init(void *p=nullptr);
	};
}

using namespace n_synchronized;

#endif
