#ifndef __FASTCALL_H
#define __FASTCALL_H

#include "keyword.h"

namespace n___fastcall {
	class C__fastcall :public n_keyword::Ckeyword
	{
	public:
		C__fastcall();
		int my_init(void *p=nullptr);
	};
}

using namespace n___fastcall;

#endif
