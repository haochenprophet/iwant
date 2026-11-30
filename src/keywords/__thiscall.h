#ifndef __THISCALL_H
#define __THISCALL_H

#include "keyword.h"

namespace n___thiscall {
	class C__thiscall :public n_keyword::Ckeyword
	{
	public:
		C__thiscall();
		int my_init(void *p=nullptr);
	};
}

using namespace n___thiscall;

#endif
