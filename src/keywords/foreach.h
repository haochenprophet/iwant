#ifndef FOREACH_H
#define FOREACH_H

#include "keyword.h"

namespace n_foreach {
	class Cforeach :public n_keyword::Ckeyword
	{
	public:
		Cforeach();
		int my_init(void *p=nullptr);
	};
}

using namespace n_foreach;

#endif
