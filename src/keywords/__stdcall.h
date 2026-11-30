#ifndef __STDCALL_H
#define __STDCALL_H

#include "keyword.h"

namespace n___stdcall {
	class C__stdcall :public n_keyword::Ckeyword
	{
	public:
		C__stdcall();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___stdcall;

#endif
