#ifndef FTP_REPLY_H
#define FTP_REPLY_H

#include "object/object.h"

#include <string>
#include <vector>

namespace n_ftp {

	// RFC 959 reply: three digits, '-' marks a multiline continuation, ' '
	// marks the final line.  The code semantics are protocol-defined.
	class CftpReply : public Object
	{
	public:
		int code;
		string text;
		std::vector<string> lines;

	public:
		CftpReply();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;
		void clear_all();
		int parse_line(const string &line);
		bool positive() const;       // 2xx
		bool intermediate() const;   // 1xx
		bool negative() const;       // 4xx/5xx
	};

} // namespace n_ftp
using namespace n_ftp;

#endif // FTP_REPLY_H
