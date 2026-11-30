#ifndef FRIEND_AS_H
#define FRIEND_AS_H

#include "keyword.h"

namespace n_friend_as {
	class Cfriend_as :public n_keyword::Ckeyword
	{
	public:
		Cfriend_as();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_friend_as;

#endif
