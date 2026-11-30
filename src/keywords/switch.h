#ifndef SWITCH_H
#define SWITCH_H

#include "keyword.h"

namespace n_switch {
	class Cswitch :public n_keyword::Ckeyword
	{
	public:
		Cswitch();
		int my_init(void *p=nullptr);
	};
}

using namespace n_switch;

#endif
