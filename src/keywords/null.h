#ifndef NULL_H
#define NULL_H

#include "keyword.h"

namespace n_null {
	class Cnull :public n_keyword::Ckeyword
	{
	public:
		Cnull();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_null;

#endif
