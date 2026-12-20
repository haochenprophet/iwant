#ifndef __ENCODING___H
#define __ENCODING___H

#include "keyword.h"

namespace n___ENCODING__ {
	class C__ENCODING__ :public n_keyword::Ckeyword
	{
	public:
		C__ENCODING__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___ENCODING__;

#endif
