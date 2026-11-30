#ifndef DEPRECATED_H
#define DEPRECATED_H

#include "keyword.h"

namespace n_deprecated {
	class Cdeprecated :public n_keyword::Ckeyword
	{
	public:
		Cdeprecated();
		int my_init(void *p=nullptr);
	};
}

using namespace n_deprecated;

#endif
