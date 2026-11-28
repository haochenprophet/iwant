#ifndef FILEPATH_H
#define FILEPATH_H

#include "object/object.h"

namespace n_filePath {

	class CfilePath :public Object
	{
	public:
		CfilePath();
		~CfilePath();
		int my_init(void *p=nullptr);
		int basename(char *path);//last component
		int dirname(char *path);//directory part
		int ext(char *path);//extension without dot
		int join(char *dir, char *name);//join with platform separator
		int normalize(char *path);//"." and ".." and separator cleanup
		int realpath(char *path);//absolute path with links resolved
		int temp(char *path);//temporary name in same directory
	};

}

using namespace n_filePath;

#endif
