#ifndef WHILE_H
#define WHILE_H

#include "keyword.h"

namespace n_while {
	class Cwhile :public n_keyword::Ckeyword
	{
	public:
		Cwhile();
		int my_init(void *p=nullptr);
	};
}

using namespace n_while;

#endif
