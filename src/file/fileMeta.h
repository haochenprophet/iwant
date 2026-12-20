#ifndef FILEMETA_H
#define FILEMETA_H

#include "object/object.h"

namespace n_fileMeta {

	class CfileMeta :public Object
	{
	public:
		CfileMeta();
		~CfileMeta();
		int my_init(void *p=nullptr);
		int stat(char *f_name);//file metadata: type,size,mode,uid,gid,time,inode,links
		int type(char *f_name);//regular,directory,symlink,other
		int times(char *f_name, long long set_time=0, int set=0);//print or set modify time
		int chmod(char *f_name, int mode);//access mode
		int truncate(char *f_name, size_t size);//resize file
		int touch(char *f_name);//create file or update its times
		int du(char *dir, unsigned long long *total=nullptr);//directory disk usage
	private:
		int scan_du(char *dir, unsigned long long *total, int depth);
		int is_dir(char *f_name);
	};

}

using namespace n_fileMeta;

#endif
