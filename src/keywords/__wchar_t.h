#ifndef __WCHAR_T_H
#define __WCHAR_T_H

#include "keyword.h"

namespace n___wchar_t {
	class C__wchar_t :public n_keyword::Ckeyword
	{
	public:
		C__wchar_t();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___wchar_t;

#endif
