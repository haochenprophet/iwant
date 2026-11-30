#ifndef __FASTCALL_H
#define __FASTCALL_H

#include "keyword.h"

namespace n___fastcall {
	class C__fastcall :public n_keyword::Ckeyword
	{
	public:
		C__fastcall();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___fastcall;

#endif
