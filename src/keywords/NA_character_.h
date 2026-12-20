#ifndef NA_CHARACTER__H
#define NA_CHARACTER__H

#include "keyword.h"

namespace n_NA_character_ {
	class CNA_character_ :public n_keyword::Ckeyword
	{
	public:
		CNA_character_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NA_character_;

#endif
