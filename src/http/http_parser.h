#ifndef HTTP_PARSER_H
#define HTTP_PARSER_H

#include "socket/socket.h"

#include "object/object.h"
#include "http_message.h"
#include "socket/socket_stream.h"

#include <string>

namespace n_http {

	class ChttpParser : public Object
	{
	public:
		ChttpParser();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int parse_head(const string &head, ChttpMessage &msg, string *err = nullptr);
		int read_head(CnetStream &io, ChttpMessage &msg, string *err = nullptr);
		int read_message(CnetStream &io, ChttpMessage &msg, bool no_body,
			size_t max_body, string *err = nullptr);
		int read_body_length(CnetStream &io, long long length, string &body,
			size_t max_body, string *err = nullptr);
		int read_chunked(CnetStream &io, string &body, size_t max_body,
			string *err = nullptr);

	private:
		int parse_start_line(const string &line, ChttpMessage &msg, string *err);
	};

} // namespace n_http
using namespace n_http;

#endif // HTTP_PARSER_H
