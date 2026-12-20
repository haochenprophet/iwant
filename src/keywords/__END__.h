#ifndef __END___H
#define __END___H

#include "keyword.h"

namespace n___END__ {
	class C__END__ :public n_keyword::Ckeyword
	{
	public:
		C__END__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___END__;

#endif
