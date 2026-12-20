#ifndef ANYOBJECT_H
#define ANYOBJECT_H

#include "keyword.h"

namespace n_AnyObject {
	class CAnyObject :public n_keyword::Ckeyword
	{
	public:
		CAnyObject();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_AnyObject;

#endif
